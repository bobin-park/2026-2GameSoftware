"""Create shared Blender axe/pickaxe meshes aligned to a common right-hand grip."""
import bpy, json, math, struct, hashlib
from pathlib import Path
from mathutils import Matrix

ROOT=Path(__file__).resolve().parents[2]
ART=ROOT/'Art/Blender/HandTools_v01'
OUT=ROOT/'SimpleGame/Assets/Models/Tools_v1'
ART.mkdir(parents=True,exist_ok=True)
OUT.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
C=Matrix(((1,0,0,0),(0,0,1,0),(0,-1,0,0),(0,0,0,1)))

def material(name,color):
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*color,1)
    m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(*color,1)
    p.inputs['Roughness'].default_value=.78
    return m

wood=material('Warm carved tool wood',(.29,.13,.045))
wrap=material('Linen grip cord',(.50,.35,.16))
stone=material('Forged grey tool head',(.28,.30,.29))
edge=material('Worn sharpened edge',(.46,.47,.43))

def move(obj,col,mat):
    for old in list(obj.users_collection):
        old.objects.unlink(obj)
    col.objects.link(obj)
    obj.data.materials.append(mat)
    return obj

def cylinder(name,p,radius,depth,col,mat):
    bpy.ops.mesh.primitive_cylinder_add(vertices=12,radius=radius,depth=depth,location=p)
    o=move(bpy.context.object,col,mat)
    o.name=name
    bevel=o.modifiers.new('Soft carved edges','BEVEL')
    bevel.width=.004
    bevel.segments=2
    return o

def box(name,p,scale,col,mat,bevel=.008):
    bpy.ops.mesh.primitive_cube_add(size=1,location=p)
    o=move(bpy.context.object,col,mat)
    o.name=name
    o.scale=scale
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    mod=o.modifiers.new('Rounded worn edges','BEVEL')
    mod.width=bevel
    mod.segments=2
    return o

def mesh(name,points,faces,col,mat):
    data=bpy.data.meshes.new(name)
    data.from_pydata(points,[],faces)
    data.materials.append(mat)
    o=bpy.data.objects.new(name,data)
    col.objects.link(o)
    bevel=o.modifiers.new('Soft tool outline','BEVEL')
    bevel.width=.005
    bevel.segments=2
    return o

specs=[]
for label in ('Axe','Pickaxe'):
    col=bpy.data.collections.new('HandTool_'+label)
    bpy.context.scene.collection.children.link(col)
    cylinder(label+' wooden haft',(0,0,.33),.026,.66,col,wood)
    for i in range(6):
        cylinder(label+' grip cord '+str(i),(0,0,.13+i*.018),.030,.012,col,wrap)
    if label=='Axe':
        box('Axe eye block',(-.015,0,.585),(.13,.085,.13),col,stone)
        points=[(.035,-.035,.64),(.035,.035,.64),(.035,-.035,.53),(.035,.035,.53),
                (.235,-.012,.70),(.235,.012,.70),(.235,-.012,.49),(.235,.012,.49)]
        mesh('Broad axe blade',points,[(0,1,3,2),(0,4,5,1),(2,3,7,6),(0,2,6,4),(1,5,7,3),(4,6,7,5)],col,stone)
        box('Bright axe edge',(.237,0,.595),(.012,.027,.213),col,edge,.003)
    else:
        box('Pickaxe eye', (0,0,.60),(.11,.085,.10),col,stone)
        for sign in (-1,1):
            sections=[(0,.60,.047),(.13,.62,.035),(.23,.57,.020),(.30,.50,.002)]
            pts=[]
            for x,z,r in sections:
                pts.extend([(sign*x,-r,z-r),(sign*x,r,z-r),(sign*x,r,z+r),(sign*x,-r,z+r)])
            faces=[(0,3,2,1),(12,13,14,15)]
            for j in range(3):
                for k in range(4):
                    faces.append((j*4+k,j*4+(k+1)%4,(j+1)*4+(k+1)%4,(j+1)*4+k))
            if sign < 0:
                faces=[tuple(reversed(face)) for face in faces]
            mesh('Pickaxe tapered tine '+str(sign),pts,faces,col,stone)
    specs.append((label,col))

source=ART/'Woodland_Hand_Tools_v01.blend'
bpy.ops.wm.save_as_mainfile(filepath=str(source))
deps=bpy.context.evaluated_depsgraph_get()
def display(v):
    return 12.92*v if v<=.0031308 else 1.055*v**(1/2.4)-.055
reports=[]
for label,col in specs:
    rows=[]
    skipped=0
    for obj in col.objects:
        evaluated=obj.evaluated_get(deps)
        data=evaluated.to_mesh()
        data.calc_loop_triangles()
        transform=C@evaluated.matrix_world
        normal=transform.to_3x3().inverted().transposed()
        for tri in data.loop_triangles:
            points=[transform@data.vertices[i].co for i in tri.vertices]
            if (points[1]-points[0]).cross(points[2]-points[0]).length_squared<1e-16:
                skipped+=1
                continue
            color=tuple(display(v) for v in data.materials[tri.material_index].diffuse_color[:3])
            for li in tri.loops:
                p=transform@data.vertices[data.loops[li].vertex_index].co
                n=(normal@data.corner_normals[li].vector).normalized()
                rows.append((*p,*n,*color,0))
        evaluated.to_mesh_clear()
    bottom=min(v[1] for v in rows)
    rows=[(v[0],v[1]-bottom,*v[2:]) for v in rows]
    assert 0<len(rows)<90000
    payload=b''.join(struct.pack('<10f',*v) for v in rows)
    checksum=14695981039346656037
    for byte in payload:
        checksum=((checksum^byte)*1099511628211)&0xffffffffffffffff
    (OUT/(label.lower()+'.sgmesh')).write_bytes(struct.pack('<8sIIIIQ',b'SGMESH1\0',1,40,len(rows),len(payload),checksum)+payload)
    reports.append(dict(name=label,vertices=len(rows),triangles=len(rows)//3,grip_height=.18-bottom,degenerate_removed=skipped))
(OUT/'manifest.json').write_text(json.dumps(dict(source=str(source.relative_to(ROOT)),source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),tools=reports),indent=2)+'\n',encoding='utf-8')
print('HAND_TOOLS_EXPORT_OK',reports,flush=True)
