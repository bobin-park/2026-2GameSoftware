"""Read approved sources, export bounded shared meshes and render UI icons.

No source blend is overwritten. Wearable parts are fitted in monkey bind space;
the engine attaches them through the existing animated bone palette.
"""
import bpy
import hashlib
import json
import math
import struct
import sys
from pathlib import Path
from mathutils import Matrix, Vector
import numpy as np
sys.path.insert(0,str(Path(__file__).resolve().parent))
from crafting_prop_fit import fit, is_hood

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'SimpleGame/Assets/Models/Crafting_v1'
ICONS = ROOT / 'SimpleGame/Assets/UI/Items'
SPECS = [('Rope_v01', 'rope', .22), ('FiberBag_v01', 'fiber-bag', .6),
         ('ClayPot_v01', 'clay-pot', .55), ('DryingRack_v01', 'drying-rack', .5),
         ('RainCover_v01', 'rain-cover', .18)]
reports = []
anchors = {}
OUT.mkdir(parents=True, exist_ok=True)
ICONS.mkdir(parents=True, exist_ok=True)


def checksum(data):
    value = 14695981039346656037
    for byte in data:
        value = ((value ^ byte) * 1099511628211) & 0xffffffffffffffff
    return value


def srgb(v):
    return 12.92*v if v <= .0031308 else 1.055*v**(1/2.4)-.055


def export(collection, name, ratio, predicate=lambda obj: True, fitted=None, scale=None, pivot=None,
           pivot_xy=None):
    triangles = []
    for obj in collection.objects:
        if obj.type != 'MESH' or not predicate(obj):
            continue
        reduce = obj.modifiers.new('Runtime reduction only', 'DECIMATE')
        reduce.ratio = ratio
        evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh = evaluated.to_mesh()
        matrix = evaluated.matrix_world
        if fitted:
            for vertex in mesh.vertices:
                vertex.co = fit(fitted, matrix @ vertex.co)
            mesh.update()
            matrix = Matrix.Identity(4)
        mesh.calc_loop_triangles()
        normal_matrix = matrix.to_3x3().inverted().transposed()
        for triangle in mesh.loop_triangles:
            base = mesh.materials[triangle.material_index].diffuse_color[:3]
            a, b, c = (matrix @ mesh.vertices[index].co for index in triangle.vertices)
            face_normal = (b - a).cross(c - a).normalized()
            row = []
            for index, loop in zip(triangle.vertices, triangle.loops):
                source = matrix @ mesh.vertices[index].co
                p = source
                n = (normal_matrix @ mesh.corner_normals[loop].vector).normalized()
                if n.length_squared < .99:
                    n = face_normal
                pigment = .94+.06*math.sin(source.x*31+source.y*43+source.z*37)
                rgb = [srgb(max(0,min(1,c*pigment))) for c in base]
                row.append((p,n,rgb))
            triangles.append(row)
        evaluated.to_mesh_clear()
        obj.modifiers.remove(reduce)
    positions = [p for tri in triangles for p,_,_ in tri]
    low = Vector([min(p[i] for p in positions) for i in range(3)])
    high = Vector([max(p[i] for p in positions) for i in range(3)])
    if pivot is None:
        pivot = Vector((0,0,low.z)) if fitted else Vector(((low.x+high.x)/2,(low.y+high.y)/2,low.z))
    if pivot_xy is not None:
        pivot.x,pivot.y = pivot_xy
    if scale is None:
        scale = 1 if fitted else .95/max(high-low)
    if fitted:
        anchors[name] = float(pivot.z)
    records = []
    skipped = 0
    for tri in triangles:
        face=[]
        for p,n,rgb in tri:
            p = (p-pivot)*scale
            face.append(struct.unpack('<10f',struct.pack('<10f',p.x,p.z,-p.y,n.x,n.z,-n.y,*rgb,0)))
        a,b,c = [Vector(v[:3]) for v in face]
        if (b-a).cross(c-a).length_squared <= 1e-16:
            skipped += 1
            continue
        records.extend(face)
    assert 0 < len(records) <= 90000
    assert all(math.isfinite(v) for row in records for v in row)
    payload = b''.join(struct.pack('<10f',*row) for row in records)
    data = struct.pack('<8sIIIIQ',b'SGMESH1\0',1,40,len(records),len(payload),checksum(payload))+payload
    (OUT/(name+'.sgmesh')).write_bytes(data)
    reports.append(dict(file=name+'.sgmesh',vertices=len(records),triangles=len(records)//3,
                        sha256=hashlib.sha256(data).hexdigest(),pivot_blender=list(pivot),
                        scale=scale,degenerate_triangles_skipped=skipped))
    return scale,pivot


for key,name,ratio in SPECS:
    source = ROOT/'Art/Blender/Resources'/key/(key+'.blend')
    digest = hashlib.sha256(source.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(source))
    col = bpy.data.collections['Model_'+key]
    before = len(reports)
    if name == 'drying-rack':
        # All four variants share one pivot and scale, preserving their registration.
        scale,pivot = export(col,name,ratio,lambda o:not o.get('visibility_state'))
        for index,food in enumerate(['banana','mushroom','seaweed']):
            cord = 'Drying state hanging cord'+('' if index==0 else '.'+str(index).zfill(3))
            _,food_pivot = export(col,'rack-'+food,ratio,
                   lambda o,f=food,c=cord: f in o.name or o.name==c, scale=scale,
                   pivot_xy=(pivot.x,pivot.y))
            anchors['rack-'+food] = float(food_pivot.z*scale)
    else:
        export(col,name,ratio)
    if name == 'fiber-bag':
        export(col,'bag-worn',ratio,fitted='bag-worn')
    if name == 'rain-cover':
        export(col,'cover-body',ratio,lambda o:not is_hood(o),fitted='cover-body')
        export(col,'cover-hood',ratio,is_hood,fitted='cover-hood')
    for report in reports[before:]:
        report['source'] = str(source.relative_to(ROOT))
        report['source_sha256'] = digest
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
    print('CRAFT_PROP_EXPORTED',key,flush=True)

# Assemble 5 square cells without filtering across resource boundaries.
pixels=[]
for _,name,_ in SPECS:
    img=bpy.data.images.load(str(ICONS/(name+'-v1.png')),check_existing=False)
    pixels.append(np.array(img.pixels[:],dtype=np.float32).reshape(256,256,4))
atlas=bpy.data.images.new('Crafting item atlas',width=1280,height=256,alpha=True)
atlas.pixels.foreach_set(np.concatenate(pixels,axis=1).ravel())
atlas.filepath_raw=str(ICONS/'crafting-props-v1.png')
atlas.file_format='PNG'
atlas.save()
(OUT/'manifest.json').write_text(json.dumps(dict(meshes=reports,wearable_floor_offsets=anchors),indent=2)+'\n')
header='// Generated by Tools/Blender/export_crafting_props.py. Do not edit.\n#pragma once\n\nnamespace tutorial\n{\nnamespace crafting_props\n{\n'
for name,value in anchors.items():
    header+='constexpr float '+''.join(s.title() for s in name.split('-'))+'Floor = '+format(value,'.9f')+'f;\n'
header+='} // namespace crafting_props\n} // namespace tutorial\n'
(ROOT/'SimpleGame/CraftingPropAnchors.h').write_text(header)
print('CRAFTING_EXPORT_OK',json.dumps(anchors),flush=True)
