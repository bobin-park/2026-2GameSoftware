"""Native source checks, separate from game/runtime validation."""
import bpy
import json
import math
import sys
from pathlib import Path
import numpy as np
import bmesh

root=Path(__file__).resolve().parents[2]
out=root/'Art/Blender/Monkey3D_v06'
bpy.ops.wm.open_mainfile(filepath=str(out/'Woodland_Monkey_3D_v06.blend'))
rig=bpy.data.objects['Monkey_Rig_v06']
assert len(rig.data.bones)==75
source_only='--source-only' in sys.argv
if not source_only:assert len(list((out/'Renders').glob('*.png')))==8
assert len(list((out/'Textures').glob('*.png')))==7
face_map=bpy.data.images['A_SimpleFace_BaseColor']
assert tuple(face_map.size)==(2048,2048) and face_map.packed_file
head=bpy.data.objects['Simple rounded A head']
assert head.data.materials[0].name=='Simple A face baked paint'
assert all(im.packed_file for im in bpy.data.images if im.name.startswith(('Fur_','Cream_','Palm_','Brush_')))
for side in ['L','R']:
    assert rig.data.bones['thigh_'+side].parent.name=='pelvis'
    assert rig.data.bones['upper_arm_'+side].parent.name=='scapula_'+side
    assert rig.data.bones['forearm_'+side].parent.name=='upper_arm_'+side
    assert rig.data.bones['eye_'+side].parent.name=='head'
    assert 'Seated eye '+side not in bpy.data.objects
assert not any(ob.name.startswith(('Ink eyelid','Brown iris','Pupil','Eye catchlight')) for ob in bpy.data.objects)
body=bpy.data.objects['Unified sculpted body']
assert len(body.data.vertices)>1000
assert body.data.color_attributes.get('BodyColor') is not None
bm=bmesh.new()
bm.from_mesh(body.data)
assert all(e.is_manifold for e in bm.edges),'Open or nonmanifold body edges'
unvisited=set(bm.verts)
components=0
while unvisited:
    components+=1
    pending=[unvisited.pop()]
    while pending:
        v=pending.pop()
        for edge in v.link_edges:
            other=edge.other_vert(v)
            if other in unvisited:
                unvisited.remove(other)
                pending.append(other)
bm.free()
assert components==1,components
for ob in bpy.data.objects:
    if ob.type!='MESH' or not ob.modifiers:continue
    assert ob.data.uv_layers,ob.name
    for v in ob.data.vertices:
        total=sum(g.weight for g in v.groups)
        assert abs(total-1)<1e-5,(ob.name,v.index,total)

max_loop_error=0
sole_errors=[]
edges=np.array([tuple(e.vertices) for e in body.data.edges])
rest=np.array([tuple(body.matrix_world@v.co) for v in body.data.vertices])
rest_lengths=np.linalg.norm(rest[edges[:,0]]-rest[edges[:,1]],axis=1)
max_edge_stretch=1
for action in ['Monkey_v06_Idle','Monkey_v06_Walk']:
    rig.animation_data.action=bpy.data.actions[action]
    snapshots=[]
    for frame in [1,7,13,19,25]:
        bpy.context.scene.frame_set(frame)
        graph=bpy.context.evaluated_depsgraph_get()
        coords=[]
        sole=10
        for ob in bpy.data.objects:
            if ob.type!='MESH' or not ob.modifiers:continue
            ev=ob.evaluated_get(graph)
            mesh=ev.to_mesh()
            p=np.array([tuple(ob.matrix_world@v.co) for v in mesh.vertices])
            assert np.isfinite(p).all(),ob.name
            if ob==body:
                sole=min(sole,float(p[:,2].min()))
                lengths=np.linalg.norm(p[edges[:,0]]-p[edges[:,1]],axis=1)
                max_edge_stretch=max(max_edge_stretch,float((lengths/np.maximum(rest_lengths,1e-8)).max()))
            coords.append(p)
            ev.to_mesh_clear()
        sole_errors.append(abs(sole))
        if frame in [1,25]:snapshots.append(np.concatenate(coords))
    max_loop_error=max(max_loop_error,float(np.max(np.abs(snapshots[0]-snapshots[1]))))
assert max_loop_error<1e-4,max_loop_error
assert max(sole_errors)<.002,sole_errors
assert max_edge_stretch<6,max_edge_stretch
report={'native_reopen':True,'bones':75,'renders':8,'packed_maps':7,
        'face':'one rounded mesh, baked surface expression, reserved eye bones',
        'renders_checked':not source_only,
        'body_connected_components':components,'body_closed_manifold':True,
        'weights_normalized':True,'max_loop_error':max_loop_error,
        'max_edge_stretch':max_edge_stretch,
        'max_sole_error':max(sole_errors),'runtime_verified':False}
(out/('validation-source.json' if source_only else 'validation.json')).write_text(json.dumps(report,indent=2),encoding='utf-8')
print('MONKEY_V06_VALIDATION_OK',json.dumps(report))
