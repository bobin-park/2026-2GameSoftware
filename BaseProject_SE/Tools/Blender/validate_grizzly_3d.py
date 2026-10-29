"""Reopen the native grizzly and inspect its actual sculpt/material payload."""
import bpy,bmesh,json,math,hashlib
from pathlib import Path
from mathutils import Vector

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'Art/Blender/Grizzly3D_v01'
SOURCE=OUT/'Woodland_Grizzly_3D_v01.blend'
before=hashlib.sha256(SOURCE.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
model=bpy.data.collections['Grizzly_Export_Visuals']
body=bpy.data.objects['Grizzly continuous sculpted body']
assert body.type=='MESH' and len(body.data.vertices)>5000
bm=bmesh.new()
bm.from_mesh(body.data)
bad=sum(not edge.is_manifold for edge in bm.edges)
bm.free()
assert bad==0,('open primary body edges',bad)
assert len([o for o in model.objects if 'fore claw' in o.name])==10
assert len([o for o in model.objects if 'hind claw' in o.name])==10
assert not any(o.type=='ARMATURE' for o in model.objects)
assert all(o.type=='MESH' and o.data.uv_layers for o in model.objects)
minimum=Vector((1e6,1e6,1e6))
maximum=Vector((-1e6,-1e6,-1e6))
triangles=0
deps=bpy.context.evaluated_depsgraph_get()
for obj in model.objects:
    evaluated=obj.evaluated_get(deps)
    mesh=evaluated.to_mesh()
    mesh.calc_loop_triangles()
    triangles+=len(mesh.loop_triangles)
    for vertex in mesh.vertices:
        p=evaluated.matrix_world@vertex.co
        assert all(math.isfinite(v) for v in p)
        minimum=Vector(tuple(min(minimum[i],p[i]) for i in range(3)))
        maximum=Vector(tuple(max(maximum[i],p[i]) for i in range(3)))
    evaluated.to_mesh_clear()
assert minimum.z>-.05 and maximum.z>2.5
textures=[]
for image in bpy.data.images:
    if image.name.startswith('Grizzly'):
        assert tuple(image.size)==(1024,1024) and image.packed_file
        path=OUT/'Textures'/(image.name+'.png')
        assert path.is_file()
        textures.append(dict(name=image.name,sha256=hashlib.sha256(path.read_bytes()).hexdigest(),color_space=image.colorspace_settings.name))
assert len(textures)==6
for name in ('Grizzly umber brushed coat','Grizzly ochre muzzle','Grizzly worn ivory claws'):
    nodes=bpy.data.materials[name].node_tree.nodes
    assert any(node.type=='NORMAL_MAP' for node in nodes)
    assert any(node.type=='BUMP' for node in nodes)
assert hashlib.sha256(SOURCE.read_bytes()).hexdigest()==before
report=dict(source_sha256=before,body_manifold=True,body_vertices=len(body.data.vertices),
            model_objects=len(model.objects),evaluated_triangles=triangles,minimum=list(minimum),maximum=list(maximum),
            fore_claws=10,hind_claws=10,textures=textures,source_reopened=True,
            skeleton_created=False,game_runtime_verified=False)
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print('GRIZZLY_NATIVE_VALIDATION_OK',report,flush=True)
