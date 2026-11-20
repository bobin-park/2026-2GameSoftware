"""Check evaluated armour and articulated legs at every baked attack frame."""
import bpy
from mathutils.bvhtree import BVHTree
from mathutils import Vector
from collections import Counter
from pathlib import Path
import json
scene=bpy.context.scene
obs=[o for o in scene.objects if o.type=='MESH' and o.name!='Studio sand']
hits=Counter()
for f in range(1,74):
    scene.frame_set(f)
    deps=bpy.context.evaluated_depsgraph_get()
    trees=[]
    for ob in obs:
        o=ob.evaluated_get(deps)
        m=o.data
        pts=[o.matrix_world@v.co for v in m.vertices]
        box=[o.matrix_world@Vector(p) for p in o.bound_box]
        bounds=[(min(p[a] for p in box),max(p[a] for p in box)) for a in range(3)]
        tree=BVHTree.FromPolygons(pts,[list(p.vertices) for p in m.polygons])
        for name,other,b in trees:
            if not any(s.startswith(('Scute','Femur','Tibia','Tarsus')) for s in (name,ob.name)):
                continue
            if all(lo<=hi2 and lo2<=hi for (lo,hi),(lo2,hi2) in zip(bounds,b)) and tree.overlap(other):
                hits[name+' / '+ob.name]+=1
        trees.append((ob.name,tree,bounds))
report=dict(frames=73,shell_parts=len(bpy.data.collections["01 | Dorsal armour"].objects),leg_parts=len(bpy.data.collections["02 | Walking limbs"].objects),intersecting_pairs=hits)
Path(bpy.data.filepath).with_name('articulation-check.json').write_text(json.dumps(report,indent=2))
print(report)
