import bpy, json
from pathlib import Path
root=Path(__file__).resolve().parents[2]/'Art/Blender'
def snapshot(path):
    bpy.ops.wm.open_mainfile(filepath=str(path))
    return {o.name:(sorted(tuple(round(c,6) for c in v.co) for v in o.data.vertices),
                     tuple(tuple(row) for row in o.matrix_world))
            for o in bpy.data.collections['Model_WoodlandBeetle'].objects if o.type=='MESH'}
a=snapshot(root/'WoodlandBeetle/WoodlandBeetle.blend')
b=snapshot(root/'WoodlandBeetle_Carved/WoodlandBeetle_Carved.blend')
differences=[n for n in b if a[n]!=b[n]]
print('GEOMETRY_DIFFERENCES',differences,flush=True)
assert not differences
assert set(a)-set(b)=={'Lower face border'}
(root/'WoodlandBeetle_Carved/geometry_check.json').write_text(json.dumps(dict(
    body_and_horn_unchanged=True,remaining_meshes_identical_within_1e_6=True,
    removed_mesh='Lower face border',mesh_count=len(b)),indent=2),encoding='utf-8')
