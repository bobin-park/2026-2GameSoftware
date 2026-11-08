"""Validate four independent authoring sources; does not test game runtime."""
import bpy
import hashlib
import json
import math
from pathlib import Path
from mathutils import Vector

ROOT=Path(__file__).resolve().parents[2]
reports=[]
for key in ['Banana_v01','Seaweed_v01','MushroomSoup_v01','BananaSkewer_v01']:
    source=ROOT/'Art/Blender/Resources'/key/(key+'.blend')
    digest=hashlib.sha256(source.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(source))
    models=[c for c in bpy.data.collections if c.name.startswith('Model_')]
    assert len(models)==1 and models[0].name=='Model_'+key
    points=[]
    triangles=0
    for obj in models[0].objects:
        assert obj.type=='MESH'
        evaluated=obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        data=evaluated.to_mesh()
        data.calc_loop_triangles()
        assert data.materials and all(material and material.use_nodes for material in data.materials)
        assert data.uv_layers.active and all(math.isfinite(v) for uv in data.uv_layers.active.data for v in uv.uv)
        assert all(math.isfinite(v) for vertex in data.vertices for v in vertex.co)
        points.extend(evaluated.matrix_world@vertex.co for vertex in data.vertices)
        triangles+=len(data.loop_triangles)
        evaluated.to_mesh_clear()
    low=[min(p[i] for p in points) for i in range(3)]
    high=[max(p[i] for p in points) for i in range(3)]
    assert abs(low[2])<.005, (key,'ground_pivot',low)
    assert all(high[i]>low[i] for i in range(3))
    assert hashlib.sha256(source.read_bytes()).hexdigest()==digest
    reports.append(dict(resource=key,source_sha256=digest,objects=len(models[0].objects),
                        triangles=triangles,minimum=low,maximum=high,
                        reopened=True,finite_coordinates=True,uv=True,materials=True))
pot=ROOT/'Art/Blender/Resources/ClayPot_v01/ClayPot_v01.blend'
existing=json.loads((ROOT/'SimpleGame/Assets/Models/Crafting_v1/manifest.json').read_text(encoding='utf-8'))
old=next(m for m in existing['meshes'] if m['file']=='clay-pot.sgmesh')
assert hashlib.sha256(pot.read_bytes()).hexdigest()==old['source_sha256']
result=dict(resources=reports,approved_clay_pot_unchanged=True,game_applied=False,game_runtime_verified=False)
(ROOT/'Art/Blender/Food_Review_v01/validation.json').write_text(json.dumps(result,indent=2)+'\n',encoding='utf-8')
print('FOOD_PROPS_NATIVE_VALIDATION_OK',flush=True)
