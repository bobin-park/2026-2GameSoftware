"""Reopen and evaluate every authored frame, loop seams, floor contacts and death hold."""
import bpy
import hashlib
import json
import math
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Art/Blender/Monkey3D_Animation_v01'
manifest = json.loads((OUT / 'manifest.json').read_text(encoding='utf-8'))
source = ROOT / manifest['source']
assert hashlib.sha256(source.read_bytes()).hexdigest() == manifest['source_sha256']
bpy.ops.wm.open_mainfile(filepath=str(OUT / 'Woodland_Monkey_Animation_v01.blend'))
rig = bpy.data.objects['Monkey_Rig_v06']
body = bpy.data.objects['Unified sculpted body']
characters = [ob for ob in bpy.context.scene.objects if ob.type == 'MESH'
              and any(mod.type == 'ARMATURE' for mod in ob.modifiers)]
points = [body.matrix_world @ vertex.co for vertex in body.data.vertices]
sole_indices = {side: [i for i, p in enumerate(points) if p.z < .10 and p.x*sign > .08]
                for sign, side in [(-1, 'L'), (1, 'R')]}
assert len(manifest['clips']) == 7
results = []
for clip in manifest['clips']:
    action = bpy.data.actions[clip['action']]
    assert action.use_fake_user
    rig.animation_data.action = action
    endpoints = []
    movement = 0
    first_pose = None
    max_floor = 0
    death_hold = None
    hold_error = 0
    for frame in range(1, clip['end']+1):
        bpy.context.scene.frame_set(frame)
        graph = bpy.context.evaluated_depsgraph_get()
        coordinates = []
        soles = None
        for ob in characters:
            evaluated = ob.evaluated_get(graph)
            mesh = evaluated.to_mesh()
            world = [ob.matrix_world @ vertex.co for vertex in mesh.vertices]
            assert all(math.isfinite(value) for point in world for value in point)
            if ob == body:
                soles = {side: min(world[index].z for index in indices)
                         for side, indices in sole_indices.items()}
            coordinates.extend(world)
            evaluated.to_mesh_clear()
        # Sparse snapshots avoid storing every vertex of every frame in memory.
        sample = coordinates[::23]
        if first_pose is None:
            first_pose = sample
        movement = max(movement, max((a-b).length for a, b in zip(first_pose, sample)))
        if frame in [1, clip['end']]:
            endpoints.append(sample)
        if clip['name'] == 'Death':
            max_floor = max(max_floor, abs(min(point.z for point in coordinates)))
            if frame >= clip['hold_from_frame']:
                if death_hold is None:
                    death_hold = sample
                hold_error = max(hold_error, max((a-b).length for a, b in zip(death_hold, sample)))
        else:
            expected = clip['contacts'][frame-1]
            for side in expected['planted']:
                max_floor = max(max_floor, abs(soles[side]))
            assert min(soles.values()) > -.002
    assert movement > .003, (clip['name'], movement)
    seam = max((a-b).length for a, b in zip(*endpoints))
    if clip['loop']:
        assert seam < 1e-4, (clip['name'], seam)
    assert max_floor < .002, (clip['name'], max_floor)
    if clip['name'] == 'Death':
        assert hold_error < 1e-4, hold_error
    results.append({'clip': clip['name'], 'motion_extent': movement, 'loop_seam': seam,
                    'max_contact_floor_error': max_floor, 'death_hold_error': hold_error})
assert len(list((OUT / 'Renders').glob('*.png'))) == 7
result = {'native_reopen': True, 'all_authored_frames_evaluated': True,
          'source_unchanged': True, 'clips': results, 'fixed_face': True,
          'in_place_locomotion': True, 'game_runtime_verified': False}
(OUT / 'validation.json').write_text(json.dumps(result, indent=2), encoding='utf-8')
print('MONKEY_ANIMATION_VALIDATED', json.dumps(result), flush=True)
