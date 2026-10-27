"""Approved A model-target adaptation. Native sculpt, maps, rig and actions v4.

Rebuilds only Art/Blender/Monkey3D_v04. Does not replace game assets or earlier art.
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
OUT = ROOT/'Art/Blender/Monkey3D_v04'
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

# Large slightly asymmetric face panel flows over the head; shallow ellipsoids fused.
head=ell('Head',(0,-.015,1.995),(.535,.390,.49),fur,'head')
faceparts=[]
for s in [-1,1]:
    faceparts.append(ell('Face temple sculpt',(s*.160,-.310,2.075),(.230,.125,.290),cream,record=False))
    faceparts.append(ell('A rounded cheek sculpt',(s*.225,-.345,1.925),(.250,.145,.205),cream,record=False))
faceparts.append(ell('A short projecting muzzle',(0,-.370,1.875),(.270,.170,.170),cream,record=False))
parts=[(o,b) for o,b in parts if o!=head]
face=union('Blended A head base',[head]+faceparts,.010,fur,'head')
bpy.context.view_layer.objects.active=face
blend=face.modifiers.new('Broad cheek and brow blending','SMOOTH')
blend.factor=.8
blend.iterations=20
bpy.ops.object.modifier_apply(modifier=blend.name)
face_tree=BVHTree.FromPolygons([face.matrix_world@v.co for v in face.data.vertices],
                              [list(p.vertices) for p in face.data.polygons])
eye_mat=plain('Integrated iris and sclera',(.3,.2,.1),.18)
enodes,elinks=eye_mat.node_tree.nodes,eye_mat.node_tree.links
eye_color=enodes.new('ShaderNodeVertexColor')
eye_color.layer_name='EyeColor'
eye_bsdf=enodes.get('Principled BSDF')
eye_bsdf.inputs['Coat Weight'].default_value=.08
eye_bsdf.inputs['Coat Roughness'].default_value=.12
lid_line=plain('Soft eyelid crease',(.13,.052,.023))
def to_linear(rgb):
    a=np.array(rgb)
    return np.where(a<=.04045,a/12.92,((a+.055)/1.055)**2.4)
def soften(a,b,x):
    t=max(0,min(1,(x-a)/(b-a)))
    return t*t*(3-2*t)
# Analytic radial shader keeps the pupil round at any render resolution.
coords=enodes.new('ShaderNodeTexCoord')
center=enodes.new('ShaderNodeVectorMath')
center.operation='SUBTRACT'
center.inputs[1].default_value=(.5,.5,.5)
elinks.new(coords.outputs['Generated'],center.inputs[0])
direction=enodes.new('ShaderNodeVectorMath')
direction.operation='NORMALIZE'
elinks.new(center.outputs['Vector'],direction.inputs[0])
dot=enodes.new('ShaderNodeVectorMath')
dot.operation='DOT_PRODUCT'
dot.inputs[1].default_value=Vector((.035,-1,.025)).normalized()
elinks.new(direction.outputs['Vector'],dot.inputs[0])
square=enodes.new('ShaderNodeMath')
square.operation='MULTIPLY'
elinks.new(dot.outputs['Value'],square.inputs[0])
elinks.new(dot.outputs['Value'],square.inputs[1])
subtract=enodes.new('ShaderNodeMath')
subtract.operation='SUBTRACT'
subtract.inputs[0].default_value=1
elinks.new(square.outputs[0],subtract.inputs[1])
radial_node=enodes.new('ShaderNodeMath')
radial_node.operation='SQRT'
elinks.new(subtract.outputs[0],radial_node.inputs[0])
ramp=enodes.new('ShaderNodeValToRGB')
ramp.color_ramp.interpolation='EASE'
stops=[(0,(.025,.018,.012)),(.27,(.025,.018,.012)),(.31,(.24,.12,.045)),
       (.54,(.40,.22,.09)),(.62,(.23,.105,.035)),(.68,(.92,.89,.79)),(1,(.92,.89,.79))]
ramp.color_ramp.elements.remove(ramp.color_ramp.elements[1])
for index,(pos,rgb) in enumerate(stops):
    element=ramp.color_ramp.elements[0] if index==0 else ramp.color_ramp.elements.new(pos)
    element.position=pos
    element.color=(*to_linear(rgb),1)
elinks.new(radial_node.outputs[0],ramp.inputs[0])
elinks.new(ramp.outputs['Color'],eye_bsdf.inputs['Base Color'])
for s in [-1,1]:
    ell('Ear fur',(s*.535,.01,1.995),(.245,.14,.225),fur,'head')
    ell('Ear recessed warm rim',(s*.565,-.111,1.999),(.170,.032,.155),palm,'head')
    ell('Ear warm interior',(s*.565,-.136,1.999),(.151,.025,.136),cream,'head')
    # A seated eyeball with iris/pupil painted on the SAME spherical surface.
    # No stack of white/iris/pupil discs and no decorative catchlight geometry.
    side='L' if s<0 else 'R'
    ex,ey,ez=s*.180,-.410,2.095
    cutter=ell('Temporary orbital cutter',(ex,ey,ez),(.118,.14,.125),cream,record=False)
    bpy.ops.object.select_all(action='DESELECT')
    face.select_set(True)
    bpy.context.view_layer.objects.active=face
    boolean=face.modifiers.new('Recessed eye socket','BOOLEAN')
    boolean.operation='DIFFERENCE'
    boolean.solver='EXACT'
    boolean.object=cutter
    bpy.ops.object.modifier_apply(modifier=boolean.name)
    bpy.data.objects.remove(cutter,do_unlink=True)
    eye=ell('Seated eye '+side,(ex,ey,ez),(.108,.090,.115),eye_mat,'eye_'+side,segments=64,rings=48)
    colors=eye.data.color_attributes.new(name='EyeColor',type='FLOAT_COLOR',domain='POINT')
    gaze=Vector((.035,-1,.025)).normalized()
    for vertex in eye.data.vertices:
        normal=Vector((vertex.co.x/.108,vertex.co.y/.090,vertex.co.z/.115)).normalized()
        cos_angle=normal.dot(gaze)
        radial=math.sqrt(max(0,1-cos_angle*cos_angle))
        angle=math.atan2(normal.z,normal.x)
        sclera=to_linear((.79,.75,.65))
        iris_col=to_linear((.30,.16,.065))*(1+.14*math.sin(angle*37+radial*21))
        col=sclera
        if cos_angle>0:
            iris_weight=1-soften(.66,.70,radial)
            limbal=1-.35*math.exp(-((radial-.64)/.035)**2)
            col=sclera*(1-iris_weight)+iris_col*limbal*iris_weight
            pupil_weight=1-soften(.28,.32,radial)
            col=col*(1-pupil_weight)+np.array((.002,.001,.0005))*pupil_weight
        colors.data[vertex.index].color=(*col,1)
    # Upper/lower lids span from the globe to the uncut facial surface.
    lv,lf=[],[]
    count,levels=64,7
    for j in range(levels):
        t=j/(levels-1)
        for i in range(count):
            angle=i/count*math.tau
            co,si=math.cos(angle),math.sin(angle)
            xi,zi=.104*co,(.090 if si>0 else .080)*si
            xo,zo=.180*co,(.152 if si>0 else .140)*si
            inside_y=ey-.090*math.sqrt(max(.001,1-(xi/.108)**2-(zi/.115)**2))-.002
            hit,_,_,_=face_tree.ray_cast(Vector((ex+xo,-3,ez+zo)),Vector((0,1,0)))
            outside_y=hit.y-.001 if hit else -.37
            lv.append((ex+xi*(1-t)+xo*t,
                       inside_y*(1-t)+outside_y*t-.006*math.sin(math.pi*t),
                       ez+zi*(1-t)+zo*t))
            if j:
                a=(j-1)*count+i
                b=(j-1)*count+(i+1)%count
                lf.append((a,a+count,b+count,b))
    lm=bpy.data.meshes.new('Almond eyelid surface')
    lm.from_pydata(lv,[],lf)
    lm.update()
    lid=bpy.data.objects.new('Anatomical eyelids '+side,lm)
    scene.collection.objects.link(lid)
    lm.materials.append(cream)
    for p in lm.polygons:p.use_smooth=True
    parts.append((lid,'head'))
    crease=[]
    for i in range(9):
        a=i/8*math.pi
        dx,dz=.104*math.cos(a),.090*math.sin(a)
        yy=ey-.090*math.sqrt(max(.001,1-(dx/.108)**2-(dz/.115)**2))-.005
        crease.append((ex+dx,yy,ez+dz))
    curve('Upper lid fine crease',crease,[.1,.4,.7,.9,1,.9,.7,.4,.1],lid_line,depth=.0035)
    curve('Soft expressive brow',[(s*.08,-.421,2.280),(s*.165,-.432,2.302),(s*.250,-.395,2.280)],
          [.15,.8,.2],palm,depth=.017)
# Fuse the eyelid rims into the facial sculpture to remove the oval patch seam.
face_skin=[face]+[o for o,b in parts if o.name.startswith('Anatomical eyelids')]
for lid in face_skin[1:]:
    bpy.context.view_layer.objects.active=lid
    solid=lid.modifiers.new('Lid skin thickness','SOLIDIFY')
    solid.thickness=.018
    solid.offset=-1
    bpy.ops.object.modifier_apply(modifier=solid.name)
parts=[(o,b) for o,b in parts if o not in face_skin]
face=union('Sculpted face with integrated eyelids',face_skin,.006,cream,'head')
face.name='Unified A head'
cheeks=face.data.color_attributes.new(name='HeadColor',type='FLOAT_COLOR',domain='POINT')
for v in face.data.vertices:
    p=face.matrix_world@v.co
    metric=min(((p.x-s*.160)/.230)**2+((p.z-2.075)/.290)**2 for s in [-1,1])
    metric=min(metric,*[((p.x-s*.225)/.250)**2+((p.z-1.925)/.205)**2 for s in [-1,1]],
               (p.x/.270)**2+((p.z-1.875)/.170)**2)
    skin=(1-soften(.85,1.08,metric))*(1-soften(-.33,-.24,p.y))
    col=to_linear((.46,.20,.10))*(1-skin)+to_linear((.95,.79,.57))*skin
    amount=.23*math.exp(-((abs(p.x)-.280)/.12)**2-((p.z-1.925)/.080)**2)
    amount*=skin*(1-soften(-.34,-.27,p.y))
    col=col*(1-amount)+to_linear((.95,.56,.38))*amount
    cheeks.data[v.index].color=(*col,1)
face_mat=fur.copy()
face_mat.name='Unified A fur and facial skin'
fn,fl=face_mat.node_tree.nodes,face_mat.node_tree.links
color_node=next(n for n in fn if n.type=='TEX_IMAGE' and n.image.name=='Fur_BaseColor')
tint=fn.new('ShaderNodeVertexColor')
tint.layer_name='HeadColor'
head_variation=fn.new('ShaderNodeVectorMath')
head_variation.operation='DIVIDE'
head_variation.inputs[1].default_value=to_linear((.46,.20,.10))
fl.new(color_node.outputs['Color'],head_variation.inputs[0])
mix=fn.new('ShaderNodeMixRGB')
mix.blend_type='MULTIPLY'
mix.inputs[0].default_value=1
fl.new(head_variation.outputs['Vector'],mix.inputs[1])
fl.new(tint.outputs['Color'],mix.inputs[2])
fl.new(mix.outputs['Color'],fn.get('Principled BSDF').inputs['Base Color'])
face.data.materials.clear()
face.data.materials.append(face_mat)
ell('Small rounded nose',(0.010,-.552,1.968),(.056,.031,.038),palm,'head')
smile_tree=BVHTree.FromPolygons([face.matrix_world@v.co for v in face.data.vertices],
                               [list(p.vertices) for p in face.data.polygons])
smile=[]
for xx,zz in [(-.10,1.845),(-.055,1.817),(0,1.807),(.055,1.817),(.10,1.845)]:
    hit,_,_,_=smile_tree.ray_cast(Vector((xx,-3,zz)),Vector((0,1,0)))
    smile.append((xx,hit.y-.004,zz))
curve('Gentle smile',smile,
      [.15,.7,1,.7,.15],palm,depth=.009)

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
rig=bpy.data.objects.new('Monkey_Rig_v04',ad)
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

# Short CLOSED volumetric fur strokes for the authoring look, never alpha cards.
# Kept separate from the core skin so a later game LOD/bake can omit this groom.
fur_stroke_mat=plain('Short painted fur strokes',(.3,.12,.05),.88)
fn,fl=fur_stroke_mat.node_tree.nodes,fur_stroke_mat.node_tree.links
stroke_attr=fn.new('ShaderNodeVertexColor')
stroke_attr.layer_name='FurTint'
fl.new(stroke_attr.outputs['Color'],fn.get('Principled BSDF').inputs['Base Color'])
groom_count=0
def short_fur(source,count,length,width,seed):
    random=np.random.default_rng(seed)
    mesh=source.data
    mesh.calc_loop_triangles()
    tris=np.array([tuple(t.vertices) for t in mesh.loop_triangles])
    coords=np.array([tuple(source.matrix_world@v.co) for v in mesh.vertices])
    triangle=coords[tris]
    normals=np.cross(triangle[:,1]-triangle[:,0],triangle[:,2]-triangle[:,0])
    areas=np.linalg.norm(normals,axis=1)
    probabilities=areas/areas.sum()
    chosen=random.choice(len(tris),count,p=probabilities)
    colors=mesh.color_attributes.get('HeadColor') or mesh.color_attributes.get('BodyColor')
    world_normals=np.array([tuple((source.matrix_world.to_3x3()@v.normal).normalized()) for v in mesh.vertices])
    verts,faces,tints,uvs=[],[],[],[]
    binds=[]
    for index in chosen:
        ids=tris[index]
        a,b=random.random(2)
        if a+b>1:a,b=1-a,1-b
        bary=np.array((1-a-b,a,b))
        p=Vector(bary@coords[ids])
        if source.name=='Unified A head' and p.y<-.25:
            orbit=((abs(p.x)-.18)/.13)**2+((p.z-2.095)/.135)**2
            if orbit<1 or (abs(p.x)<.13 and abs(p.z-1.825)<.05):continue
        n=Vector(bary@world_normals[ids]).normalized()
        if source.name=='Unified A head' and p.z>2.28:
            comb=Vector((-.8,.25,.1))
        elif source.name=='Unified A head' and p.y<-.2:
            comb=Vector((p.x*.8,0,-1))
        else:comb=Vector((.1,.2,-1))
        tangent=comb-n*comb.dot(n)
        if tangent.length<.01:tangent=n.cross(Vector((1,0,0)))
        tangent.normalize()
        col=bary@np.array([colors.data[int(i)].color[:3] for i in ids]) if colors else to_linear((.46,.20,.10))
        size=length*random.uniform(.7,1.25)
        if col.max()>.3:size*=.60
        axis=(n*.48+tangent*.88).normalized()
        across=axis.cross(n)
        if across.length<.001:across=axis.cross(Vector((1,0,0)))
        across.normalize()
        other=axis.cross(across).normalized()
        root=p-n*.0012
        start=len(verts)
        for ring,t in enumerate([0,.55]):
            radius=width*(1-.55*t)
            center=root+axis*size*t
            for side in range(3):
                angle=side/3*math.tau
                verts.append(tuple(center+across*(math.cos(angle)*radius)+other*(math.sin(angle)*radius)))
                uvs.append((side/3,t))
        verts.append(tuple(root+axis*size))
        uvs.append((.5,1))
        faces.append(tuple(start+i for i in [2,1,0]))
        for side in range(3):
            nxt=(side+1)%3
            faces.append(tuple(start+i for i in [side,nxt,nxt+3,side+3]))
            faces.append(tuple(start+i for i in [side+3,nxt+3,6]))
        tint=tuple(np.clip(col*random.uniform(.92,1.08),0,1))+(1,)
        tints.extend([tint]*7)
        near=int(ids[int(np.argmax(bary))])
        weights=sorted([(source.vertex_groups[g.group].name,g.weight)
                        for g in mesh.vertices[near].groups],key=lambda pair:-pair[1])[:4]
        total=sum(w for name,w in weights)
        binds.append((start,[(name,w/total) for name,w in weights]))
    if not verts:return 0
    data=bpy.data.meshes.new(source.name+' short fur')
    data.from_pydata(verts,[],faces)
    data.update()
    ob=bpy.data.objects.new(source.name+' short fur',data)
    scene.collection.objects.link(ob)
    data.materials.append(fur_stroke_mat)
    for poly in data.polygons:poly.use_smooth=True
    attr=data.color_attributes.new(name='FurTint',type='FLOAT_COLOR',domain='POINT')
    for v,col in zip(attr.data,tints):v.color=col
    uv=data.uv_layers.new(name='StrandUV')
    for loop in data.loops:uv.data[loop.index].uv=uvs[loop.vertex_index]
    groups={name:ob.vertex_groups.new(name=name) for name in segments}
    for start,weights in binds:
        indices=list(range(start,start+7))
        for name,weight in weights:groups[name].add(indices,weight,'REPLACE')
    mod=ob.modifiers.new('Groom follows source skin','ARMATURE')
    mod.object=rig
    mod.use_deform_preserve_volume=True
    parts.append((ob,'authoring_groom'))
    return len(binds)
groom_count+=short_fur(face,18000,.016,.00135,140)
groom_count+=short_fur(body,14000,.018,.00150,141)
groom_count+=short_fur(tail,3500,.014,.00110,142)
for index,(ob,bn) in enumerate(list(parts)):
    if ob.name.startswith(('A broad swept','A front soft','A rear soft','Ear fur')):
        groom_count+=short_fur(ob,650,.012,.0011,200+index)

for clip in ['Idle','Walk']:
    rig.animation_data_create()
    action=bpy.data.actions.new('Monkey_v04_'+clip)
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
rig.animation_data.action=bpy.data.actions['Monkey_v04_Idle']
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
    rig.animation_data.action=bpy.data.actions['Monkey_v04_'+action]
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
rig.animation_data.action=bpy.data.actions['Monkey_v04_Idle']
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
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Woodland_Monkey_3D_v04.blend'))
report={'version':4,'bones':len(ad.bones),'mesh_objects':len(parts),
        'authoring_fur_strokes':groom_count,
        'fur_representation':'closed tapered mesh strokes, separate skinned authoring groom',
        'style':'approved A face and full-body target interpreted in native 3D',
        'reference':'Art/Concept/MonkeyA_ModelTarget_v01/model-target-v2.png',
        'rendered_during_build':'--mesh-only' not in sys.argv,
        'vertices':sum(len(o.data.vertices) for o,b in parts),
        'actions':['Monkey_v04_Idle','Monkey_v04_Walk'],'renders':7,
        'textures':'3 albedos plus shared normal, height, roughness, 1024px packed',
        'normal_source':'derived from procedural brush height, not sculpt-baked',
        'scope':'visual pilot, voxel topology; production retopology and IK pending',
        'runtime_integrated':False}
(OUT/'manifest.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('MONKEY_V04_COMPLETE',json.dumps(report))
