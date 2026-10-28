"""Export the existing approved Torch_v01 handle, excluding studio and preview fire."""
import bpy
import hashlib
import json
import struct
from pathlib import Path
from mathutils import Matrix

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT/'Art/Blender/Torch_v01/Woodland_Handheld_Torch_v01.blend'
OUT = ROOT/'SimpleGame/Assets/Models/Torch_v1'
C = Matrix(((1,0,0,0),(0,0,1,0),(0,-1,0,0),(0,0,0,1)))

def srgb(x):
    return 12.92*x if x <= .0031308 else 1.055*x**(1/2.4)-.055

def main():
    before = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    deps = bpy.context.evaluated_depsgraph_get()
    vertices = []
    names = []
    degenerate = 0
    palette = {'Torch warm carved wood':(.46,.30,.16),'Torch flax wrap':(.66,.56,.36),
               'Torch scorched linen':(.24,.19,.12),'Torch natural cord':(.42,.32,.18),
               'Torch end grain':(.61,.43,.24)}
    for obj in sorted(bpy.data.collections['Torch_Static_Handle_Head'].objects,key=lambda o:o.name):
        if obj.type != 'MESH':
            continue
        names.append(obj.name)
        evaluated = obj.evaluated_get(deps)
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        transform = C @ evaluated.matrix_world
        normals = transform.to_3x3().inverted().transposed()
        for tri in mesh.loop_triangles:
            points = [transform @ mesh.vertices[i].co for i in tri.vertices]
            if (points[1]-points[0]).cross(points[2]-points[0]).length_squared <= 1e-16:
                degenerate += 1
                continue
            material = mesh.materials[tri.material_index]
            rgb = tuple(srgb(x) for x in palette[material.name])
            for li in tri.loops:
                p = transform @ mesh.vertices[mesh.loops[li].vertex_index].co
                n = (normals @ mesh.corner_normals[li].vector).normalized()
                vertices.append((*p,*n,*rgb,0.))
        evaluated.to_mesh_clear()
    bottom = min(v[1] for v in vertices)
    vertices = [(v[0],v[1]-bottom,*v[2:]) for v in vertices]
    assert 0 < len(vertices) <= 90000
    payload = b''.join(struct.pack('<10f',*v) for v in vertices)
    checksum = 14695981039346656037
    for byte in payload:
        checksum = ((checksum^byte)*1099511628211)&0xffffffffffffffff
    OUT.mkdir(parents=True,exist_ok=True)
    (OUT/'torch.sgmesh').write_bytes(struct.pack('<8sIIIIQ',b'SGMESH1\0',1,40,len(vertices),len(payload),checksum)+payload)
    grip = C @ bpy.data.objects['Grip_Anchor'].matrix_world.translation
    flame = C @ bpy.data.objects['Flame_Anchor'].matrix_world.translation
    info = dict(source=str(SOURCE.relative_to(ROOT)),sha256=before,objects=names,vertices=len(vertices),degenerate_removed=degenerate,
                grip=[grip.x,grip.y-bottom,grip.z],flame=[flame.x,flame.y-bottom,flame.z],
                source_unchanged=hashlib.sha256(SOURCE.read_bytes()).hexdigest()==before,
                materials='original authored palette as vertex colors; procedural microtextures not exported')
    (OUT/'manifest.json').write_text(json.dumps(info,indent=2)+'\n',encoding='utf-8')
    print('TORCH_MESH_EXPORT_OK',info)

main()
