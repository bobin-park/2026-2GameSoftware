"""Export approved food props and transparent icons without modifying art sources."""
import bpy
import hashlib
import json
import math
import struct
from pathlib import Path
from mathutils import Vector
import numpy as np

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'SimpleGame/Assets/Models/Food_v1'
ICONS=ROOT/'SimpleGame/Assets/UI/Items'
SPECS=[('Banana_v01','banana',.35),('Seaweed_v01','seaweed',.4),
       ('MushroomSoup_v01','mushroom-soup',.35),('BananaSkewer_v01','banana-skewer',.4)]
OUT.mkdir(parents=True,exist_ok=True)
ICONS.mkdir(parents=True,exist_ok=True)
reports=[]


def checksum(data):
    value=14695981039346656037
    for byte in data:
        value=((value^byte)*1099511628211)&0xffffffffffffffff
    return value


def srgb(v):
    return 12.92*v if v<=.0031308 else 1.055*v**(1/2.4)-.055


for key,name,ratio in SPECS:
    source=ROOT/'Art/Blender/Resources'/key/(key+'.blend')
    digest=hashlib.sha256(source.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(source))
    collection=bpy.data.collections['Model_'+key]
    triangles=[]
    for obj in collection.objects:
        modifier=obj.modifiers.new('Runtime reduction only','DECIMATE')
        modifier.ratio=ratio
        evaluated=obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh=evaluated.to_mesh()
        mesh.calc_loop_triangles()
        matrix=evaluated.matrix_world
        normal_matrix=matrix.to_3x3().inverted().transposed()
        for triangle in mesh.loop_triangles:
            base=mesh.materials[triangle.material_index].diffuse_color[:3]
            row=[]
            for index,loop in zip(triangle.vertices,triangle.loops):
                p=matrix@mesh.vertices[index].co
                n=(normal_matrix@mesh.corner_normals[loop].vector).normalized()
                pigment=.96+.04*math.sin(p.x*31+p.y*43+p.z*37)
                rgb=[srgb(max(0,min(1,c*pigment))) for c in base]
                row.append((p,n,rgb))
            triangles.append(row)
        evaluated.to_mesh_clear()
        obj.modifiers.remove(modifier)
    points=[p for triangle in triangles for p,_,_ in triangle]
    low=Vector([min(p[i] for p in points) for i in range(3)])
    high=Vector([max(p[i] for p in points) for i in range(3)])
    pivot=Vector(((low.x+high.x)/2,(low.y+high.y)/2,low.z))
    scale=.95/max(high-low)
    records=[]
    skipped=0
    for triangle in triangles:
        face=[]
        for p,n,rgb in triangle:
            p=(p-pivot)*scale
            face.append(struct.unpack('<10f',struct.pack('<10f',p.x,p.z,-p.y,n.x,n.z,-n.y,*rgb,0)))
        a,b,c=[Vector(v[:3]) for v in face]
        if (b-a).cross(c-a).length_squared<=1e-16:
            skipped+=1
            continue
        records.extend(face)
    assert 0<len(records)<=90000
    payload=b''.join(struct.pack('<10f',*row) for row in records)
    data=struct.pack('<8sIIIIQ',b'SGMESH1\0',1,40,len(records),len(payload),checksum(payload))+payload
    (OUT/(name+'.sgmesh')).write_bytes(data)
    reports.append(dict(file=name+'.sgmesh',vertices=len(records),triangles=len(records)//3,
                        source=str(source.relative_to(ROOT)),source_sha256=digest,
                        sha256=hashlib.sha256(data).hexdigest(),scale=scale,pivot_blender=list(pivot),
                        degenerate_triangles_skipped=skipped))
    for obj in bpy.data.collections['Presentation_NOT_EXPORT'].objects:
        if obj.type in {'MESH','FONT'}:
            obj.hide_render=True
    scene=bpy.context.scene
    scene.render.resolution_x=scene.render.resolution_y=256
    scene.render.resolution_percentage=100
    scene.render.film_transparent=True
    scene.render.filepath=str(ICONS/(name+'-v1.png'))
    bpy.ops.render.render(write_still=True)
    assert hashlib.sha256(source.read_bytes()).hexdigest()==digest
pixels=[]
for _,name,_ in SPECS:
    image=bpy.data.images.load(str(ICONS/(name+'-v1.png')),check_existing=False)
    pixels.append(np.array(image.pixels[:],dtype=np.float32).reshape(256,256,4))
atlas=bpy.data.images.new('Food item atlas',width=1024,height=256,alpha=True)
atlas.pixels.foreach_set(np.concatenate(pixels,axis=1).ravel())
atlas.filepath_raw=str(ICONS/'food-props-v1.png')
atlas.file_format='PNG'
atlas.save()
(OUT/'manifest.json').write_text(json.dumps(reports,indent=2)+'\n',encoding='utf-8')
print('FOOD_PROPS_EXPORT_OK',flush=True)
