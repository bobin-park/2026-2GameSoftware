"""Organic 3D monkey look-development v2. Native mesh, packed maps and deform rig.

Rebuilds only Art/Blender/Monkey3D_v02. Does not replace game assets or v01.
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
OUT = ROOT/'Art/Blender/Monkey3D_v02'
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
def field(cutoff):
    a = rng.normal(size=(N,N))
    freq = np.fft.fftfreq(N)
    fy,fx = np.meshgrid(freq,freq)
    filt = np.exp(-(fx*fx + fy*fy)/(cutoff*cutoff))
    a = np.fft.ifft2(np.fft.fft2(a)*filt).real
    return a / max(a.std(),1e-6)
broad = field(.012)
brush = field(.065)
grain = rng.normal(size=(N,N))
height = np.clip(.5 + .10*brush + .025*grain,0,1)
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
for name,rgb in [('Fur',(.36,.145,.068)),('Cream',(.91,.71,.46)),('Palm',(.12,.075,.052))]:
    rgb = np.array(rgb)
    values = np.clip(rgb[None,None,:]*(1+.055*broad[:,:,None]+.018*brush[:,:,None]),0,1)
    albedo = image(name+'_BaseColor',values)
    mat = bpy.data.materials.new(name+'_brushed_matte')
    mat.diffuse_color=(*rgb,1)
    mat.use_nodes=True
    nodes,links=mat.node_tree.nodes,mat.node_tree.links
    bsdf=nodes.get('Principled BSDF')
    bsdf.inputs['Specular IOR Level'].default_value=.22
    bsdf.inputs['Roughness'].default_value=.85
    def tex(im):
        t=nodes.new('ShaderNodeTexImage')
        t.image=im
        return t
    links.new(tex(albedo).outputs['Color'],bsdf.inputs['Base Color'])
    links.new(tex(rough_im).outputs['Color'],bsdf.inputs['Roughness'])
    nm=nodes.new('ShaderNodeNormalMap')
    nm.inputs['Strength'].default_value=.12
    links.new(tex(normal_im).outputs['Color'],nm.inputs['Color'])
    bump=nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value=.08
    bump.inputs['Distance'].default_value=.006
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

def ell(name,loc,scale,mat,bone='chest',record=True):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=32,ring_count=20,location=loc)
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
bodypieces=[ell('Torso sculpt',(0,.025,1.10),(.345,.255,.46),fur,record=False),
            ell('Chest sculpt',(0,.01,1.38),(.32,.245,.28),fur,record=False),
            ell('Neck sculpt',(0,.015,1.60),(.20,.19,.24),fur,record=False)]
for s,side in [(-1,'L'),(1,'R')]:
    bodypieces.append(curve('Arm sculpt',[(s*.25,.01,1.46),(s*.39,.035,1.23),(s*.465,-.045,1.01)],
                            [1.35,1.11,.72],fur,record=False,depth=.105))
    bodypieces.append(ell('Deltoid sculpt',(s*.27,.025,1.43),(.145,.145,.18),fur,record=False))
    bodypieces.append(ell('Shoulder blade sculpt',(s*.14,.205,1.37),(.15,.075,.18),fur,record=False))
    bodypieces.append(curve('Leg sculpt',[(s*.17,.025,.91),(s*.235,-.055,.60),(s*.21,-.015,.16)],
                            [1.42,1.06,.64],fur,record=False,depth=.127))
    bodypieces.append(ell('Haunch sculpt',(s*.15,.105,.86),(.17,.18,.22),fur,record=False))
    bodypieces.append(ell('Knee sculpt',(s*.235,-.065,.60),(.128,.132,.145),fur,record=False))
body=union('Unified sculpted body',bodypieces,.024,fur)

# Large slightly asymmetric face panel flows over the head; shallow ellipsoids fused.
head=ell('Head',(0,-.015,1.995),(.535,.385,.49),fur,'head')
faceparts=[]
for s in [-1,1]:
    faceparts.append(ell('Face sculpt',(s*.165,-.327,2.04),(.235,.112,.307),cream,record=False))
faceparts.append(ell('Cheek muzzle sculpt',(0,-.352,1.865),(.29,.16,.19),cream,record=False))
face=union('Single sculpted cream face',faceparts,.012,cream,'head')
for s in [-1,1]:
    ell('Ear fur',(s*.535,.01,1.995),(.235,.135,.214),fur,'head')
    ell('Ear recessed charcoal rim',(s*.565,-.104,1.999),(.165,.036,.151),ink,'head')
    ell('Ear warm interior',(s*.565,-.13,1.999),(.143,.028,.126),cream,'head')
    # Eyes retain the original curious, slightly worried gaze rather than a toy smile.
    ex=s*.164
    ell('Ink eyelid',(ex,-.432,2.087),(.104,.034,.135),ink,'head')
    ell('Eye',(ex,-.455,2.087),(.086,.029,.115),ivory,'head')
    ell('Brown iris',(ex+.018,-.480,2.077),(.049,.014,.068),iris,'head')
    ell('Pupil',(ex+.025,-.492,2.078),(.031,.009,.049),ink,'head')
    ell('Eye catchlight',(ex+.004,-.501,2.117),(.018,.008,.022),glint,'head')
    curve('Tapered eyebrow',[(s*.09,-.437,2.285),(s*.155,-.431,2.315),(s*.222,-.40,2.294)],
          [.3,1,.35],ink,depth=.022)
ell('Nose',(0.018,-.510,1.965),(.057,.034,.039),ink,'head')
ell('Open curious mouth',(.023,-.494,1.827),(.063,.019,.027),ink,'head')
curve('Lower lip',[(-.025,-.495,1.80),(.022,-.501,1.792),(.061,-.485,1.806)],
      [.2,.65,.15],palm,depth=.012)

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
    hs=[ell('Palm sculpt',(s*.467,-.055,.962),(.105,.10,.13),palm,record=False)]
    for j in range(4):
        hx=s*.467+(j-1.5)*.047
        length=[.062,.083,.077,.057][j]
        hs.append(ell('Finger sculpt',(hx,-.093,.933-length*.70),(.027,.050,length),palm,record=False))
    hs.append(ell('Thumb sculpt',(s*.385,-.108,.976),(.050,.065,.073),palm,record=False))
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
palette=[linear_color((.36,.145,.068)),linear_color((.12,.075,.052)),linear_color((.91,.71,.46))]
for v in body.data.vertices:
    p=body.matrix_world@v.co
    hand=smoothstep(.28,.36,abs(p.x))*(1-smoothstep(.99,1.09,p.z))
    foot=1-smoothstep(.21,.34,p.z)
    dark_weight=max(hand,foot)
    color=palette[0]*(1-dark_weight)+palette[1]*dark_weight
    patch=(p.x/.208)**2+((p.z-1.13)/.335)**2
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
tailpts=[(0,.225,.91),(.02,.46,.80),(.09,.75,.81),(.19,1.01,.99),
         (.24,1.12,1.27),(.24,1.10,1.54),(.24,.99,1.73),(.24,.82,1.77),
         (.24,.70,1.64),(.24,.74,1.52)]
tail=curve('Tapered prehensile tail',tailpts,[1.15,1.10,1.0,.92,.85,.77,.70,.61,.54,.44],
           fur,'tail',depth=.070)
ell('Tail warm tip',tailpts[-1],(.033,.035,.050),cream,'tail_4')

# Directional fur tufts use tapered volume, not fur cards or repeated tubes.
for j,(xx,zz,lean) in enumerate([(-.18,2.39,-.16),(-.07,2.44,-.10),(.045,2.45,.015),(.15,2.40,.10)]):
    curve('Swept crown tuft '+str(j),[(xx,.015,zz),(xx+lean*.35,.016,zz+.10),
          (xx+lean,.04,zz+.17)], [1,.65,.015],fur,'head',depth=.042)
for s in [-1,1]:
    for z,w in [(2.16,.45),(1.91,.46),(1.46,.28)]:
        bn='head' if z>1.7 else 'chest'
        curve('Silhouette fur tuft',[(s*w,.04,z),(s*(w+.07),.06,z-.04),
              (s*(w+.10),.07,z-.09)],[1,.55,.01],fur,bn,depth=.035)

# Short irregular charcoal hatches reinforce brush direction near temples/crown.
for s in [-1,1]:
    for j in range(5):
        z=2.30+j*.018
        xx=s*(.275+j*.025)
        endx,endz=xx+s*.027,z-.045
        if max((xx/.535)**2+((z-1.995)/.49)**2,
               (endx/.535)**2+((endz-1.995)/.49)**2)>.96:
            continue
        def surface(a,b):
            return -.015-.385*math.sqrt(max(.02,1-(a/.535)**2-((b-1.995)/.49)**2))-.001
        curve('Temple ink hatch',[(xx,surface(xx,z),z),(endx,surface(endx,endz),endz)],
              [.6,.05],palm,'head',depth=.004)

# 20-bone edit rig including knees/elbows and articulated constant-length tail.
ad=bpy.data.armatures.new('Monkey organic skeleton')
rig=bpy.data.objects.new('Monkey_Rig_v02',ad)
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
bone('chest',(0,0,.86),(0,0,1.62),'root')
bone('head',(0,0,1.62),(0,0,2.3),'chest')
for s,side in [(-1,'L'),(1,'R')]:
    bone('upper_arm_'+side,(s*.25,.01,1.46),(s*.40,0,1.23),'chest')
    bone('forearm_'+side,(s*.40,0,1.23),(s*.465,-.045,1.01),'upper_arm_'+side)
    bone('hand_'+side,(s*.465,-.045,1.01),(s*.467,-.09,.88),'forearm_'+side)
    bone('thigh_'+side,(s*.17,.025,.91),(s*.235,.005,.61),'root')
    bone('shin_'+side,(s*.235,.005,.61),(s*.21,-.015,.23),'thigh_'+side)
    bone('foot_'+side,(s*.21,-.015,.23),(s*.21,-.27,.09),'shin_'+side)
for j in range(5):
    a=tailpts[min(j*2,8)]
    b=tailpts[min(j*2+2,9)]
    bone('tail_'+str(j),a,b,'root' if j==0 else 'tail_'+str(j-1))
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
            names=['chest']+[k for k in segments if k.startswith(
                ('upper_arm_','forearm_','hand_','thigh_','shin_','foot_'))]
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
    action=bpy.data.actions.new('Monkey_v02_'+clip)
    rig.animation_data.action=action
    for frame in range(1,26):
        t=(frame-1)/24*math.tau
        for p in rig.pose.bones:
            p.rotation_mode='XYZ'
            p.rotation_euler=(0,0,0)
            p.location=(0,0,0)
        rig.pose.bones['chest'].rotation_euler.y=.014*math.sin(t)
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
rig.animation_data.action=bpy.data.actions['Monkey_v02_Idle']
scene.frame_set(1)

# Grounded illustrative lighting, warm charcoal contours, restrained highlights.
ground=plain('Preview olive floor',(.23,.265,.15))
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
scene.render.use_freestyle=True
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
    rig.animation_data.action=bpy.data.actions['Monkey_v02_'+action]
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
rig.animation_data.action=bpy.data.actions['Monkey_v02_Idle']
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
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Woodland_Monkey_3D_v02.blend'))
report={'version':2,'bones':len(ad.bones),'mesh_objects':len(parts),
        'vertices':sum(len(o.data.vertices) for o,b in parts),
        'actions':['Monkey_v02_Idle','Monkey_v02_Walk'],'renders':7,
        'textures':'3 albedos plus shared normal, height, roughness, 1024px packed',
        'normal_source':'derived from procedural brush height, not sculpt-baked',
        'scope':'visual pilot, voxel topology; production retopology and IK pending',
        'runtime_integrated':False}
(OUT/'manifest.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('MONKEY_V02_COMPLETE',json.dumps(report))
