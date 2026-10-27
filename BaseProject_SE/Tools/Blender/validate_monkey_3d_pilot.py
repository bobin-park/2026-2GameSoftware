import bpy
import math
from pathlib import Path

root = Path(__file__).resolve().parents[2]
out = root/'Art/Blender/Monkey3D_v01'
bpy.ops.wm.open_mainfile(filepath=str(out/'Woodland_Monkey_3D_v01.blend'))
rig = bpy.data.objects['Monkey_Rig']
assert len(rig.data.bones) == 11
assert all(im.packed_file for im in bpy.data.images if im.name.endswith('_BrushColor'))
for action in ['Monkey_Idle','Monkey_Walk']:
    rig.animation_data.action = bpy.data.actions[action]
    for frame in [1,7,13,19,25]:
        bpy.context.scene.frame_set(frame)
        graph = bpy.context.evaluated_depsgraph_get()
        for ob in bpy.data.objects:
            if ob.type != 'MESH' or not ob.modifiers:
                continue
            ev = ob.evaluated_get(graph)
            mesh = ev.to_mesh()
            assert all(math.isfinite(c) for v in mesh.vertices for c in v.co), ob.name
            ev.to_mesh_clear()
assert len(list((out/'Renders').glob('*.png'))) == 5
print('MONKEY_PILOT_VALIDATION_OK: native reopen, 11 bones, 2 actions, finite deformation, 5 renders')
