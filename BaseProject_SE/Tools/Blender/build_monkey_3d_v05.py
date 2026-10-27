"""Approved A model-target adaptation. Native sculpt, maps, rig and actions v4.

Rebuilds only Art/Blender/Monkey3D_v05. Does not replace game assets or earlier art.
"""
import bpy
import json
import math
import sys
from pathlib import Path
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT/'Art/Blender/Monkey3D_v05'
OUT.mkdir(parents=True, exist_ok=True)
(OUT/'Renders').mkdir(exist_ok=True)
(OUT/'Textures').mkdir(exist_ok=True)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 48
scene.cycles.use_denoising = True
scene.render.resolution_x = scene.render.resolution_y = 1200
scene.render.resolution_percentage = 100
scene.world.color = (.22,.22,.22)
scene.view_settings.view_transform = 'AgX'
scene.view_settings.look = 'AgX - Medium High Contrast'

# Non-periodic, multiscale brushed maps: no grid of intersecting sine waves.
N = 1024
rng = np.random.default_rng(2307)
def field(cutoff,anisotropy=1):
    a = rng.normal(size=(N,N))
    freq = np.fft.fftfreq(N)
    fy,fx = np.meshgrid(freq,freq)
    filt = np.exp(-((fx*anisotropy)**2 + fy*fy)/(cutoff*cutoff))
    a = np.fft.ifft2(np.fft.fft2(a)*filt).real
    return a / max(a.std(),1e-6)
broad = field(.012)
brush = field(.15,2)
grain = rng.normal(size=(N,N))
height = np.clip(.5 + .065*brush + .012*grain,0,1)
gy,gx = np.gradient(height)
normal = np.stack((-gx*2,-gy*2,np.ones_like(gx)),axis=-1)
normal /= np.linalg.norm(normal,axis=-1,keepdims=True)

def image(name, values, data=False):
    rgba = np.ones((N,N,4),dtype=np.float32)
    if values.ndim == 2:
        rgba[:,:,:3] = values[:,:,None]
    else:
        rgba[:,:,:3] = values
    im = bpy.data.images.new(name,width=N,height=N)
    if data: im.colorspace_settings.name='Non-Color'
    im.pixels.foreach_set(rgba.ravel())
    im.filepath_raw = str(OUT/'Textures'/(name+'.png'))
    im.file_format='PNG'
    im.save()
    im.pack()
    return im

height_im = image('Brush_Height',height,True)
normal_im = image('Brush_NormalGL',normal*.5+.5,True)
rough_im = image('Brush_Roughness',np.clip(.82+.035*broad,.65,.96),True)
materials = {}
for name,rgb in [('Fur',(.46,.20,.10)),('Cream',(.95,.79,.57)),('Palm',(.26,.13,.075))]:
    rgb = np.array(rgb)
    values = np.clip(rgb[None,None,:]*(1+.025*broad[:,:,None]+.012*brush[:,:,None]),0,1)
    albedo = image(name+'_BaseColor',values)
    mat = bpy.data.materials.new(name+'_brushed_matte')
    mat.diffuse_color=(*rgb,1)
    mat.use_nodes=True
    nodes,links=mat.node_tree.nodes,mat.node_tree.links
    bsdf=nodes.get('Principled BSDF')
    bsdf.inputs['Specular IOR Level'].default_value=.22
    bsdf.inputs['Roughness'].default_value=.78
    def tex(im):
        t=nodes.new('ShaderNodeTexImage')
        t.image=im
        return t
    links.new(tex(albedo).outputs['Color'],bsdf.inputs['Base Color'])
    links.new(tex(rough_im).outputs['Color'],bsdf.inputs['Roughness'])
    nm=nodes.new('ShaderNodeNormalMap')
    nm.inputs['Strength'].default_value=.08
    links.new(tex(normal_im).outputs['Color'],nm.inputs['Color'])
    bump=nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value=.05
    bump.inputs['Distance'].default_value=.003
    links.new(nm.outputs['Normal'],bump.inputs['Normal'])
    links.new(tex(height_im).outputs['Color'],bump.inputs['Height'])
    links.new(bump.outputs['Normal'],bsdf.inputs['Normal'])
    materials[name]=mat

def plain(name,rgb,rough=.8):
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*rgb,1)
    m.use_nodes=True
    p=m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(*rgb,1)
    p.inputs['Roughness'].default_value=rough
    return m
fur,cream,palm=[materials[k] for k in ['Fur','Cream','Palm']]
ink=plain('Warm charcoal ink',(.018,.010,.006))
ivory=plain('Eye ivory',(.95,.91,.79),.37)
iris=plain('Deep brown iris',(.065,.028,.012),.33)
glint=plain('Eye glint',(.99,.99,.93),.2)
parts=[]

def ell(name,loc,scale,mat,bone='chest',record=True,segments=32,rings=20):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segments,ring_count=rings,location=loc)
    ob=bpy.context.object
    ob.name=name
    ob.scale=scale
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    ob.data.materials.append(mat)
    for p in ob.data.polygons: p.use_smooth=True
    if record: parts.append((ob,bone))
    return ob

def curve(name,points,radii,mat,bone='head',record=True,depth=.1):
    cu=bpy.data.curves.new(name,'CURVE')
    cu.dimensions='3D'
    cu.resolution_u=10
    cu.bevel_depth=depth
    cu.bevel_resolution=4
    cu.use_fill_caps=True
    sp=cu.splines.new('BEZIER')
    sp.bezier_points.add(len(points)-1)
    for p,co,r in zip(sp.bezier_points,points,radii):
        p.co=co
        p.radius=r
        p.handle_left_type=p.handle_right_type='AUTO'
    ob=bpy.data.objects.new(name,cu)
    scene.collection.objects.link(ob)
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True)
    bpy.context.view_layer.objects.active=ob
    bpy.ops.object.convert(target='MESH')
    ob.data.materials.append(mat)
    for p in ob.data.polygons:p.use_smooth=True
    if record:parts.append((ob,bone))
    return ob

def unwrap(ob):
    bpy.ops.object.select_all(action='DESELECT')
    ob.select_set(True)
    bpy.context.view_layer.objects.active=ob
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=1.1,island_margin=.02)
    bpy.ops.object.mode_set(mode='OBJECT')

def union(name,objects,voxel,mat,bone='body'):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objects:o.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    bpy.ops.object.join()
    ob=bpy.context.object
    ob.name=name
    ob.data.remesh_voxel_size=voxel
    bpy.ops.object.voxel_remesh()
    smooth=ob.modifiers.new('Sculpt surface relaxation','SMOOTH')
    smooth.factor=.85
    smooth.iterations=5 if voxel>=.02 else 3
    bpy.ops.object.modifier_apply(modifier=smooth.name)
    ob.data.materials.clear()
    ob.data.materials.append(mat)
    for p in ob.data.polygons:p.use_smooth=True
    unwrap(ob)
    parts.append((ob,bone))
    return ob

# Continuous organic torso and limbs: no exposed cylinder caps or shoulder balls.
bodypieces=[ell('Torso sculpt',(0,.025,1.10),(.36,.27,.46),fur,record=False),
            ell('Chest sculpt',(0,.01,1.38),(.32,.245,.28),fur,record=False),
            ell('Neck sculpt',(0,.015,1.60),(.20,.19,.24),fur,record=False)]
for s,side in [(-1,'L'),(1,'R')]:
    bodypieces.append(curve('Arm sculpt',[(s*.26,.025,1.43),(s*.425,.035,1.16),(s*.49,-.080,.90)],
                            [1.35,1.08,.64],fur,record=False,depth=.105))
    bodypieces.append(ell('Deltoid sculpt',(s*.27,.025,1.40),(.135,.145,.18),fur,record=False))
    bodypieces.append(ell('Shoulder blade sculpt',(s*.14,.205,1.37),(.15,.075,.18),fur,record=False))
    bodypieces.append(curve('Leg sculpt',[(s*.17,.025,.91),(s*.235,-.055,.60),(s*.21,-.015,.16)],
                            [1.42,1.06,.64],fur,record=False,depth=.127))
    bodypieces.append(ell('Haunch sculpt',(s*.15,.105,.86),(.17,.18,.22),fur,record=False))
    bodypieces.append(ell('Knee sculpt',(s*.235,-.065,.60),(.128,.132,.145),fur,record=False))
body=union('Unified sculpted body',bodypieces,.024,fur)

# Simplified face: one rounded volume, a small integrated muzzle and baked paint.
def to_linear(rgb):
    a=np.array(rgb)
    return np.where(a<=.04045,a/12.92,((a+.055)/1.055)**2.4)
def soften(a,b,x):
    t=max(0,min(1,(x-a)/(b-a)))
    return t*t*(3-2*t)
face=ell('Simple rounded A head',(0,-.015,1.995),(.535,.390,.49),fur,'head',segments=96,rings=64)
for vertex in face.data.vertices:
    p=vertex.co
    z=p.z+1.995
    p.x*=1+.025*math.exp(-((z-1.90)/.22)**2)
    if p.y<0:
        front=max(0,min(1,-p.y/.390))
        p.y-=.032*math.exp(-(p.x/.29)**2-((z-1.885)/.18)**2)*front**3
face.data.update()
paint=face.data.color_attributes.new(name='HeadColor',type='FLOAT_COLOR',domain='POINT')
for vertex in face.data.vertices:
    p=face.matrix_world@vertex.co
    metric=min(((p.x-s*.155)/.235)**2+((p.z-2.065)/.285)**2 for s in [-1,1])
    metric=min(metric,(p.x/.375)**2+((p.z-1.895)/.235)**2)
    cream_weight=(1-soften(.88,1.05,metric))*(1-soften(-.30,-.18,p.y))
    col=to_linear((.46,.20,.10))*(1-cream_weight)+to_linear((.95,.79,.57))*cream_weight
    blush=.12*cream_weight*math.exp(-((abs(p.x)-.26)/.10)**2-((p.z-1.93)/.075)**2)
    col=col*(1-blush)+to_linear((.95,.57,.40))*blush
    paint.data[vertex.index].color=(*col,1)
face_mat=fur.copy()
face_mat.name='Simple A face baked paint'
nodes,links=face_mat.node_tree.nodes,face_mat.node_tree.links
bsdf=nodes.get('Principled BSDF')
fur_image=next(n for n in nodes if n.type=='TEX_IMAGE' and n.image.name=='Fur_BaseColor')
normalize=nodes.new('ShaderNodeVectorMath')
normalize.operation='DIVIDE'
normalize.inputs[1].default_value=to_linear((.46,.20,.10))
links.new(fur_image.outputs['Color'],normalize.inputs[0])
attribute=nodes.new('ShaderNodeVertexColor')
attribute.layer_name='HeadColor'
base=nodes.new('ShaderNodeMixRGB')
base.blend_type='MULTIPLY'
base.inputs[0].default_value=1
links.new(normalize.outputs['Vector'],base.inputs[1])
links.new(attribute.outputs['Color'],base.inputs[2])
current=base.outputs['Color']
# Continuous masks in the head's rest-space, later baked to a UV texture.
coordinates=nodes.new('ShaderNodeTexCoord')
scale=nodes.new('ShaderNodeVectorMath')
scale.operation='MULTIPLY'
minimum=Vector(tuple(min((face.matrix_world@v.co)[axis] for v in face.data.vertices) for axis in range(3)))
maximum=Vector(tuple(max((face.matrix_world@v.co)[axis] for v in face.data.vertices) for axis in range(3)))
scale.inputs[1].default_value=maximum-minimum
links.new(coordinates.outputs['Generated'],scale.inputs[0])
offset=nodes.new('ShaderNodeVectorMath')
offset.operation='ADD'
offset.inputs[1].default_value=minimum
links.new(scale.outputs['Vector'],offset.inputs[0])
separate=nodes.new('ShaderNodeSeparateXYZ')
links.new(offset.outputs['Vector'],separate.inputs[0])
xx,yy,zz=[separate.outputs[axis] for axis in ['X','Y','Z']]
def calc(operation,a,b=None):
    n=nodes.new('ShaderNodeMath')
    n.operation=operation
    for index,value in enumerate([a,b] if b is not None else [a]):
        if isinstance(value,(int,float,np.floating)):
            n.inputs[index].default_value=float(value)
        else:links.new(value,n.inputs[index])
    return n.outputs[0]
front=calc('LESS_THAN',yy,-.20)
def distance_ellipse(cx,cz,rx,rz):
    a=calc('DIVIDE',calc('SUBTRACT',xx,cx),rx)
    b=calc('DIVIDE',calc('SUBTRACT',zz,cz),rz)
    return calc('ADD',calc('MULTIPLY',a,a),calc('MULTIPLY',b,b))
def smooth_mask(value,lo,hi):
    ramp=nodes.new('ShaderNodeMapRange')
    ramp.interpolation_type='SMOOTHSTEP'
    ramp.clamp=True
    links.new(value,ramp.inputs['Value'])
    ramp.inputs['From Min'].default_value=lo
    ramp.inputs['From Max'].default_value=hi
    ramp.inputs['To Min'].default_value=1
    ramp.inputs['To Max'].default_value=0
    return ramp.outputs[0]
# Continuous shader mask rather than interpolating a coarse per-vertex edge.
upper=calc('MINIMUM',distance_ellipse(-.155,2.065,.235,.285),distance_ellipse(.155,2.065,.235,.285))
mask=smooth_mask(calc('MINIMUM',upper,distance_ellipse(0,1.895,.375,.235)),.94,1.07)
mask=calc('MULTIPLY',mask,smooth_mask(yy,-.30,-.18))
cream_variation=nodes.new('ShaderNodeVectorMath')
cream_variation.operation='MULTIPLY'
links.new(normalize.outputs['Vector'],cream_variation.inputs[0])
cream_variation.inputs[1].default_value=to_linear((.95,.79,.57))
painted_mask=nodes.new('ShaderNodeMixRGB')
links.new(mask,painted_mask.inputs[0])
links.new(fur_image.outputs['Color'],painted_mask.inputs[1])
links.new(cream_variation.outputs['Vector'],painted_mask.inputs[2])
current=painted_mask.outputs['Color']
def ellipse(cx,cz,rx,rz):
    a=calc('DIVIDE',calc('SUBTRACT',xx,cx),rx)
    b=calc('DIVIDE',calc('SUBTRACT',zz,cz),rz)
    radius=calc('ADD',calc('MULTIPLY',a,a),calc('MULTIPLY',b,b))
    return calc('MULTIPLY',calc('LESS_THAN',radius,1),front)
def layer(mask,rgb):
    global current
    mix=nodes.new('ShaderNodeMixRGB')
    links.new(mask,mix.inputs[0])
    links.new(current,mix.inputs[1])
    mix.inputs[2].default_value=(*to_linear(rgb),1)
    current=mix.outputs['Color']
for s in [-1,1]:
    ex,ez=s*.170,2.080
    # A's friendly eyes are painted into the curved head, without socket rings
    # or protruding pupil parts. Eye bones are reserved for later expression work.
    layer(ellipse(ex,ez,.095,.108),(.94,.91,.82))
    layer(ellipse(ex+.004,ez-.010,.057,.076),(.23,.105,.035))
    layer(ellipse(ex+.004,ez-.012,.051,.068),(.43,.23,.09))
    layer(ellipse(ex+.006,ez-.012,.028,.045),(.025,.018,.012))
    layer(ellipse(ex-.009,ez+.022,.012,.014),(.99,.98,.93))
    layer(ellipse(ex+.019,ez-.036,.005,.006),(.85,.81,.67))
    # A shallow curved brow, painted on the same surface.
    bx=calc('DIVIDE',calc('SUBTRACT',xx,ex),.074)
    arch=calc('ADD',2.247,calc('MULTIPLY',.020,calc('SUBTRACT',1,calc('MULTIPLY',bx,bx))))
    line=calc('LESS_THAN',calc('ABSOLUTE',calc('SUBTRACT',zz,arch)),.006)
    limit=calc('LESS_THAN',calc('ABSOLUTE',bx),1)
    layer(calc('MULTIPLY',calc('MULTIPLY',line,limit),front),(.28,.13,.065))
layer(ellipse(0,1.958,.043,.027),(.23,.11,.055))
layer(ellipse(-.009,1.967,.012,.005),(.43,.24,.12))
mouth_x=calc('DIVIDE',xx,.10)
mouth_z=calc('ADD',1.821,calc('MULTIPLY',.030,calc('MULTIPLY',mouth_x,mouth_x)))
mouth_line=calc('LESS_THAN',calc('ABSOLUTE',calc('SUBTRACT',zz,mouth_z)),.0055)
mouth_limit=calc('LESS_THAN',calc('ABSOLUTE',mouth_x),1)
layer(calc('MULTIPLY',calc('MULTIPLY',mouth_line,mouth_limit),front),(.29,.13,.065))
face.data.materials.clear()
face.data.materials.append(face_mat)
# Bake a real 2048px face albedo: standard texture on 3D geometry, no billboard.
bake_image=bpy.data.images.new('A_SimpleFace_BaseColor',width=2048,height=2048,alpha=True)
bake_node=nodes.new('ShaderNodeTexImage')
bake_node.image=bake_image
nodes.active=bake_node
bake_node.select=True
emission=nodes.new('ShaderNodeEmission')
links.new(current,emission.inputs['Color'])
output=nodes.get('Material Output')
links.new(emission.outputs[0],output.inputs['Surface'])
bpy.ops.object.select_all(action='DESELECT')
face.select_set(True)
bpy.context.view_layer.objects.active=face
bpy.ops.object.bake(type='EMIT',margin=16)
bake_image.filepath_raw=str(OUT/'Textures/A_SimpleFace_BaseColor.png')
bake_image.file_format='PNG'
bake_image.save()
bake_image.pack()
links.new(bsdf.outputs[0],output.inputs['Surface'])
links.new(bake_node.outputs['Color'],bsdf.inputs['Base Color'])
for s in [-1,1]:
    ell('Simple rounded ear',(s*.535,.005,1.995),(.235,.125,.210),fur,'head')
    ell('Simple cream ear interior',(s*.558,-.099,1.995),(.154,.025,.137),cream,'head')

# A surface patch follows the pear-shaped torso instead of a floating oval badge.
verts,faces=[],[]
body_tree=BVHTree.FromPolygons([body.matrix_world@v.co for v in body.data.vertices],
                               [list(p.vertices) for p in body.data.polygons])
for j in range(17):
    t=j/16
    z=.78+t*.67
    width=.205*math.sin(math.pi*t)**.55+.006
    for i in range(13):
        u=i/12*2-1
        xx=width*u
        zz=(z-1.10)/.46
        hit,normal,idx,dist=body_tree.ray_cast(Vector((xx,-3,z)),Vector((0,1,0)))
        assert hit is not None, (xx,z)
        yy=hit.y-.006
        verts.append((xx,yy,z))
        if i and j:
            a=j*13+i
            faces.append((a-14,a-13,a,a-1))
me=bpy.data.meshes.new('Belly surface')
me.from_pydata(verts,[],faces)
me.update()
belly=bpy.data.objects.new('Cream belly surface',me)
scene.collection.objects.link(belly)
me.materials.append(cream)
for p in me.polygons:p.use_smooth=True
parts.append((belly,'body'))
unwrap(belly)

# Sculpted palms with thumb and three short digits; rounded soles with toes.
for s,side in [(-1,'L'),(1,'R')]:
    hs=[ell('Palm sculpt',(s*.49,-.085,.842),(.105,.092,.13),palm,record=False)]
    for j in range(4):
        hx=s*.49+(j-1.5)*.047
        length=[.062,.083,.077,.057][j]
        hs.append(ell('Finger sculpt',(hx,-.123,.813-length*.70),(.027,.050,length),palm,record=False))
    hs.append(ell('Thumb sculpt',(s*.408,-.138,.856),(.050,.065,.073),palm,record=False))
    union('Sculpted hand '+side,hs,.009,palm,'hand_'+side)
    fs=[ell('Foot sculpt',(s*.21,-.10,.113),(.141,.195,.111),palm,record=False)]
    for j in range(4):
        fs.append(ell('Toe sculpt',(s*.21+(j-1.5)*.057,-.265,.086),(.034,.079-j*.006,.057),palm,record=False))
    fs.append(ell('Opposable big toe',(s*.095,-.19,.084),(.055,.093,.061),palm,record=False))
    union('Sculpted foot '+side,fs,.009,palm,'foot_'+side)

# One sculpted surface from shoulder to fingertips and hip to toes. Color is
# painted into this surface, so there is no cuff/boot/belly object seam.
skinpieces=[body]+[ob for ob,bn in parts if ob.name.startswith(('Sculpted hand','Sculpted foot'))]
parts=[(ob,bn) for ob,bn in parts if ob not in skinpieces and ob!=belly]
bpy.data.objects.remove(belly,do_unlink=True)
body=union('Unified sculpted body',skinpieces,.010,fur)
paint=body.data.color_attributes.new(name='BodyColor',type='FLOAT_COLOR',domain='POINT')
def smoothstep(a,b,v):
    t=max(0,min(1,(v-a)/(b-a)))
    return t*t*(3-2*t)
def linear_color(rgb):
    a=np.array(rgb)
    return np.where(a<=.04045,a/12.92,((a+.055)/1.055)**2.4)
palette=[linear_color((.46,.20,.10)),linear_color((.26,.13,.075)),linear_color((.95,.79,.57))]
for v in body.data.vertices:
    p=body.matrix_world@v.co
    hand=smoothstep(.30,.38,abs(p.x))*(1-smoothstep(.87,.99,p.z))
    foot=1-smoothstep(.21,.34,p.z)
    dark_weight=max(hand,foot)
    color=palette[0]*(1-dark_weight)+palette[1]*dark_weight
    patch=(p.x/.235)**2+((p.z-1.13)/.350)**2
    belly_weight=(1-smoothstep(.87,1.04,patch))*(1-smoothstep(-.205,-.175,p.y))
    color=color*(1-belly_weight)+palette[2]*belly_weight
    paint.data[v.index].color=(*color,1)
body_mat=fur.copy()
body_mat.name='Seamless painted body skin'
nodes,links=body_mat.node_tree.nodes,body_mat.node_tree.links
bsdf=nodes.get('Principled BSDF')
albedo=next(n for n in nodes if n.type=='TEX_IMAGE' and n.image.name=='Fur_BaseColor')
attribute=nodes.new('ShaderNodeVertexColor')
attribute.layer_name='BodyColor'
normalize=nodes.new('ShaderNodeVectorMath')
normalize.operation='DIVIDE'
normalize.inputs[1].default_value=palette[0]
links.new(albedo.outputs['Color'],normalize.inputs[0])
multiply=nodes.new('ShaderNodeMixRGB')
multiply.blend_type='MULTIPLY'
multiply.inputs[0].default_value=1
links.new(attribute.outputs['Color'],multiply.inputs[1])
links.new(normalize.outputs['Vector'],multiply.inputs[2])
links.new(multiply.outputs['Color'],bsdf.inputs['Base Color'])
body.data.materials.clear()
body.data.materials.append(body_mat)

# Longer S-curve through the base, then a compact hook; rest length never animated.
tailpts=[(0,.255,.91),(.03,.49,.80),(.19,.77,.77),(.40,.96,.94),
         (.52,1.00,1.19),(.54,.96,1.43),(.53,.84,1.60),(.52,.67,1.63),
         (.50,.56,1.52),(.49,.59,1.42)]
tail=curve('Tapered prehensile tail',tailpts,[1.15,1.10,1.0,.92,.85,.77,.70,.61,.54,.44],
           fur,'tail',depth=.070)
tail.data.materials.clear()
tail.data.materials.append(body_mat)
tail_colors=tail.data.color_attributes.new(name='BodyColor',type='FLOAT_COLOR',domain='POINT')
tail_vectors=[Vector(p) for p in tailpts]
lengths=[(b-a).length for a,b in zip(tail_vectors,tail_vectors[1:])]
for v in tail.data.vertices:
    p=tail.matrix_world@v.co
    closest=(1e9,0)
    arc=0
    for a,b,length in zip(tail_vectors,tail_vectors[1:],lengths):
        t=max(0,min(1,(p-a).dot(b-a)/(b-a).length_squared))
        d=(p-a-(b-a)*t).length
        if d<closest[0]:closest=(d,(arc+t*length)/sum(lengths))
        arc+=length
    cream_weight=smoothstep(.89,.97,closest[1])
    col=palette[0]*(1-cream_weight)+palette[2]*cream_weight
    tail_colors.data[v.index].color=(*col,1)

# Directional fur tufts use tapered volume, not fur cards or repeated tubes.
def sculpted_lock(name,control,width,depth):
    p0,p1,p2,p3=[Vector(p) for p in control]
    verts,faces=[],[]
    rings,sides=25,16
    for j in range(rings):
        t=j/(rings-1)
        c=(1-t)**3*p0+3*(1-t)**2*t*p1+3*(1-t)*t*t*p2+t**3*p3
        tangent=(3*(1-t)**2*(p1-p0)+6*(1-t)*t*(p2-p1)+3*t*t*(p3-p2)).normalized()
        wide=Vector((tangent.z,0,-tangent.x)).normalized()
        deep=tangent.cross(wide).normalized()
        taper=max(.015,(1-t)**.8*(.55+1.8*t))
        for i in range(sides):
            a=i/sides*math.tau
            verts.append(tuple(c+wide*(width*taper*math.cos(a))+deep*(depth*taper*math.sin(a))))
            if j:
                b=j*sides+i
                prev=j*sides+(i+1)%sides
                faces.append((b-sides,prev-sides,prev,b))
    faces.extend([tuple(reversed(range(sides))),tuple((rings-1)*sides+i for i in range(sides))])
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(verts,[],faces)
    mesh.update()
    ob=bpy.data.objects.new(name,mesh)
    scene.collection.objects.link(ob)
    mesh.materials.append(fur)
    for poly in mesh.polygons:poly.use_smooth=True
    parts.append((ob,'head'))
    unwrap(ob)
sculpted_lock('A broad swept forelock',[(.14,-.04,2.38),(.12,-.11,2.49),(-.08,-.12,2.58),(-.24,-.06,2.55)],.068,.065)
sculpted_lock('A front soft forelock',[(.08,-.30,2.34),(.10,-.34,2.45),(-.03,-.32,2.50),(-.14,-.24,2.45)],.060,.055)
sculpted_lock('A rear soft forelock',[(.20,.06,2.40),(.24,.03,2.48),(.12,.04,2.57),(.02,.08,2.54)],.055,.060)
for s in [-1,1]:
    for z,w in [(2.16,.45),(1.91,.46),(1.46,.28)]:
        bn='head' if z>1.7 else 'chest'
        curve('Silhouette fur tuft',[(s*w,.04,z),(s*(w+.07),.06,z-.04),
              (s*(w+.10),.07,z-.09)],[1,.55,.01],fur,bn,depth=.035)

# Anatomically informed pelvis/spine/neck, scapulae, articulated digits and eyes.
ad=bpy.data.armatures.new('Monkey organic skeleton')
rig=bpy.data.objects.new('Monkey_Rig_v05',ad)
scene.collection.objects.link(rig)
bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True)
bpy.context.view_layer.objects.active=rig
bpy.ops.object.mode_set(mode='EDIT')
segments={}
def bone(name,a,b,parent=None):
    eb=ad.edit_bones.new(name)
    eb.head,eb.tail=a,b
    if parent:eb.parent=ad.edit_bones[parent]
    segments[name]=(Vector(a),Vector(b))
bone('root',(0,0,0),(0,0,.3))
bone('pelvis',(0,.035,.80),(0,.035,.98),'root')
bone('spine',(0,.035,.98),(0,.015,1.22),'pelvis')
bone('chest',(0,.015,1.22),(0,.015,1.48),'spine')
bone('neck',(0,.015,1.48),(0,0,1.68),'chest')
bone('head',(0,0,1.68),(0,0,2.3),'neck')
for s,side in [(-1,'L'),(1,'R')]:
    bone('scapula_'+side,(s*.07,.15,1.40),(s*.26,.025,1.43),'chest')
    bone('upper_arm_'+side,(s*.26,.025,1.43),(s*.425,.035,1.16),'scapula_'+side)
    bone('forearm_'+side,(s*.425,.035,1.16),(s*.49,-.080,.90),'upper_arm_'+side)
    bone('hand_'+side,(s*.49,-.080,.90),(s*.49,-.12,.76),'forearm_'+side)
    bone('thigh_'+side,(s*.17,.025,.91),(s*.235,-.055,.60),'pelvis')
    bone('shin_'+side,(s*.235,-.055,.60),(s*.21,-.015,.23),'thigh_'+side)
    bone('foot_'+side,(s*.21,-.015,.23),(s*.21,-.27,.09),'shin_'+side)
    bone('eye_'+side,(s*.180,-.410,2.095),(s*.180,-.510,2.095),'head')
    for digit in range(4):
        xx=s*.49+(digit-1.5)*.047
        nodes=[(xx,-.09,.833),(xx,-.12,.777),(xx,-.13,.719),(xx,-.135,.681)]
        for k in range(3):
            name='finger_'+side+'_'+str(digit)+'_'+str(k)
            parent='hand_'+side if k==0 else 'finger_'+side+'_'+str(digit)+'_'+str(k-1)
            bone(name,nodes[k],nodes[k+1],parent)
    nodes=[(s*.44,-.09,.88),(s*.408,-.138,.85),(s*.397,-.16,.80)]
    for k in range(2):
        bone('thumb_'+side+'_'+str(k),nodes[k],nodes[k+1],
             'hand_'+side if k==0 else 'thumb_'+side+'_0')
    for digit in range(4):
        xx=s*.21+(digit-1.5)*.057
        nodes=[(xx,-.19,.10),(xx,-.265,.086),(xx,-.315,.078)]
        for k in range(2):
            bone('toe_'+side+'_'+str(digit)+'_'+str(k),nodes[k],nodes[k+1],
                 'foot_'+side if k==0 else 'toe_'+side+'_'+str(digit)+'_0')
    bone('hallux_'+side+'_0',(s*.16,-.10,.11),(s*.095,-.19,.084),'foot_'+side)
    bone('hallux_'+side+'_1',(s*.095,-.19,.084),(s*.075,-.26,.08),'hallux_'+side+'_0')
for j in range(5):
    a=tailpts[min(j*2,8)]
    b=tailpts[min(j*2+2,9)]
    bone('tail_'+str(j),a,b,'pelvis' if j==0 else 'tail_'+str(j-1))
bpy.ops.object.mode_set(mode='OBJECT')
rig.select_set(False)

def distance(p,a,b):
    t=max(0,min(1,(p-a).dot(b-a)/(b-a).length_squared))
    return (p-(a+(b-a)*t)).length

for ob,bn in parts:
    if not ob.data.uv_layers:unwrap(ob)
    candidates=['tail_'+str(i) for i in range(5)] if bn=='tail' else list(segments) if bn=='body' else [bn]
    groups={k:ob.vertex_groups.new(name=k) for k in candidates}
    for v in ob.data.vertices:
        if len(candidates)==1:
            groups[bn].add([v.index],1,'REPLACE')
            continue
        p=ob.matrix_world@v.co
        if bn=='body':
            # Continuous distance field; a hard Z/X classification creates
            # stretched rings at hips/armpits when neighboring vertices differ.
            names=['pelvis','spine','chest']+[k for k in segments if k.startswith(
                ('scapula_','upper_arm_','forearm_','hand_','thigh_','shin_','foot_',
                 'finger_','thumb_','toe_','hallux_'))]
            ds=[(distance(p,*segments[k]),k) for k in names]
            nearest=min(d for d,k in ds)
            weights=[math.exp(-((d-nearest)/.115)**2) for d,k in ds]
        else:
            ds=sorted([(distance(p,*segments[k]),k) for k in candidates])[:2]
            weights=[1/max(d,.028)**4 for d,k in ds]
        for (d,k),w in zip(ds,weights):groups[k].add([v.index],w/sum(weights),'REPLACE')
    mod=ob.modifiers.new('Organic skin','ARMATURE')
    mod.object=rig
    mod.use_deform_preserve_volume=True

for clip in ['Idle','Walk']:
    rig.animation_data_create()
    action=bpy.data.actions.new('Monkey_v05_'+clip)
    rig.animation_data.action=action
    for frame in range(1,26):
        t=(frame-1)/24*math.tau
        for p in rig.pose.bones:
            p.rotation_mode='XYZ'
            p.rotation_euler=(0,0,0)
            p.location=(0,0,0)
        rig.pose.bones['chest'].rotation_euler.y=.014*math.sin(t)
        rig.pose.bones['spine'].rotation_euler.y=-.008*math.sin(t)
        rig.pose.bones['head'].rotation_euler.y=-.010*math.sin(t)
        if clip=='Walk':
            for s,side in [(-1,'L'),(1,'R')]:
                wave=s*math.sin(t)
                rig.pose.bones['thigh_'+side].rotation_euler.x=.31*wave
                rig.pose.bones['shin_'+side].rotation_euler.x=-.20*max(0,-wave)
                rig.pose.bones['foot_'+side].rotation_euler.x=-.14*wave+.20*max(0,-wave)
                rig.pose.bones['upper_arm_'+side].rotation_euler.x=-.29*wave
                rig.pose.bones['forearm_'+side].rotation_euler.x=-.10-.06*wave
            rig.pose.bones['root'].location.y=.012*(1-math.cos(2*t))
        for j in range(5):
            rig.pose.bones['tail_'+str(j)].rotation_euler.z=.017*math.sin(t-j*.5)
        # Local Y of the vertical root bone is authoring world Z. Keep the lower
        # sole on the floor for each baked sample, without scaling any limb/tail.
        bpy.context.view_layer.update()
        graph=bpy.context.evaluated_depsgraph_get()
        sole=10.0
        ev=body.evaluated_get(graph)
        mesh=ev.to_mesh()
        sole=min((body.matrix_world@v.co).z for v in mesh.vertices)
        ev.to_mesh_clear()
        rig.pose.bones['root'].location.y-=sole
        for p in rig.pose.bones:
            p.keyframe_insert('rotation_euler',frame=frame)
            p.keyframe_insert('location',frame=frame)
    action.use_fake_user=True
scene.render.fps=24
scene.frame_start,scene.frame_end=1,24
rig.animation_data.action=bpy.data.actions['Monkey_v05_Idle']
scene.frame_set(1)

# Grounded illustrative lighting, warm charcoal contours, restrained highlights.
ground=plain('Preview warm ivory floor',(.72,.65,.50))
bpy.ops.mesh.primitive_plane_add(size=200)
bpy.context.object.name='Preview floor only'
bpy.context.object.data.materials.append(ground)
def light(loc,energy,size):
    bpy.ops.object.light_add(type='AREA',location=loc)
    o=bpy.context.object
    o.data.energy=energy
    o.data.shape='DISK'
    o.data.size=size
    o.rotation_euler=(Vector((0,0,1.4))-o.location).to_track_quat('-Z','Y').to_euler()
light((-3,-4,6),600,4)
light((4,-2,3),190,4)
light((0,4,5),500,3)
scene.render.use_freestyle=False
line=scene.view_layers[0].freestyle_settings.linesets[0]
line.select_crease=False
line.select_border=False
line.linestyle.color=(.055,.025,.012)
line.linestyle.thickness=1.35
bpy.ops.object.camera_add(location=(4,-7,3.7))
cam=bpy.context.object
scene.camera=cam
cam.data.type='ORTHO'
cam.data.ortho_scale=3.35
def render(name,loc,action='Idle',frame=1):
    if '--mesh-only' in sys.argv:return
    cam.location=loc
    cam.rotation_euler=(Vector((0,.16,1.32))-cam.location).to_track_quat('-Z','Y').to_euler()
    rig.animation_data.action=bpy.data.actions['Monkey_v05_'+action]
    scene.frame_set(frame)
    scene.render.filepath=str(OUT/'Renders'/name)
    bpy.ops.render.render(write_still=True)
render('04_walk_contact.png',(4,-7,3.6),'Walk',7)
render('01_front_quarter.png',(4,-7,3.6))
render('02_side.png',(7,-.5,3.0))
render('03_rear_quarter.png',(-4,7,3.6))
render('05_walk_opposite.png',(4,-7,3.6),'Walk',19)
cam.data.ortho_scale=1.78
cam.location=(2,-6,3.0)
cam.rotation_euler=(Vector((0,-.02,1.99))-cam.location).to_track_quat('-Z','Y').to_euler()
rig.animation_data.action=bpy.data.actions['Monkey_v05_Idle']
scene.frame_set(1)
scene.render.filepath=str(OUT/'Renders/06_face_detail.png')
if '--mesh-only' not in sys.argv:bpy.ops.render.render(write_still=True)
cam.data.ortho_scale=2.10
cam.location=(3,-7,2.9)
cam.rotation_euler=(Vector((0,-.02,.90))-cam.location).to_track_quat('-Z','Y').to_euler()
scene.render.filepath=str(OUT/'Renders/07_body_detail.png')
if '--mesh-only' not in sys.argv:bpy.ops.render.render(write_still=True)
cam.data.ortho_scale=3.35
cam.location=(4,-7,3.6)
cam.rotation_euler=(Vector((0,.16,1.32))-cam.location).to_track_quat('-Z','Y').to_euler()
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Woodland_Monkey_3D_v05.blend'))
report={'version':5,'bones':len(ad.bones),'mesh_objects':len(parts),
        'style':'simplified rounded A head with UV-baked facial paint',
        'reference':'Art/Concept/MonkeyA_ModelTarget_v01/model-target-v2.png',
        'rendered_during_build':'--mesh-only' not in sys.argv,
        'vertices':sum(len(o.data.vertices) for o,b in parts),
        'actions':['Monkey_v05_Idle','Monkey_v05_Walk'],'renders':7,
        'textures':'3 albedos plus shared normal, height, roughness at 1024px; face albedo at 2048px, all packed',
        'normal_source':'derived from procedural brush height, not sculpt-baked',
        'scope':'visual pilot, voxel topology; production retopology and IK pending',
        'face_representation':'one volume with integrated shallow muzzle and UV facial paint; eye bones reserved',
        'runtime_integrated':False}
(OUT/'manifest.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('MONKEY_V05_COMPLETE',json.dumps(report))
