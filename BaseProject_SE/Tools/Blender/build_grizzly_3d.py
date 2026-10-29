"""Native 3D winter grizzly look-development model. No game or earlier asset replacement."""
import bpy, json, math, random, hashlib
from pathlib import Path
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'Art/Blender/Grizzly3D_v01'
for folder in (OUT,OUT/'Textures',OUT/'Renders'):
    folder.mkdir(parents=True,exist_ok=True)
REFERENCE=ROOT/'Art/Concept/Grizzly_v02/grizzly-design-v2.png'
reference_hash=hashlib.sha256(REFERENCE.read_bytes()).hexdigest()
bpy.ops.wm.read_factory_settings(use_empty=True)
scene=bpy.context.scene
scene.render.engine='CYCLES'
scene.cycles.samples=24
scene.cycles.use_denoising=True
scene.render.resolution_x=scene.render.resolution_y=1024
scene.render.resolution_percentage=100
scene.view_settings.view_transform='AgX'
scene.view_settings.look='AgX - Medium High Contrast'
model=bpy.data.collections.new('Grizzly_Export_Visuals')
stage=bpy.data.collections.new('Presentation_NOT_EXPORT')
outlines=bpy.data.collections.new('Ink_Outline_Authoring')
for col in (model,stage,outlines):
    scene.collection.children.link(col)
rng=random.Random(42931)

# Brushed pigment maps; no external texture/groom dependency.
N=1024
nrng=np.random.default_rng(42931)
fy,fx=np.meshgrid(np.fft.fftfreq(N),np.fft.fftfreq(N),indexing='ij')
def field(cutoff,stretch=1):
    values=nrng.normal(size=(N,N))
    values=np.fft.ifft2(np.fft.fft2(values)*np.exp(-((fx*stretch)**2+fy*fy)/(cutoff*cutoff))).real
    return values/max(values.std(),1e-6)
broad=field(.012)
streak=field(.16,7)
grain=nrng.normal(size=(N,N))
height=np.clip(.5+.055*streak+.013*grain,0,1)
gy,gx=np.gradient(height)
normal=np.stack((-gx*2.2,-gy*2.2,np.ones_like(gx)),axis=-1)
normal/=np.linalg.norm(normal,axis=-1,keepdims=True)
def image(name,values,data=False):
    rgba=np.ones((N,N,4),dtype=np.float32)
    rgba[:,:,:3]=values[:,:,None] if values.ndim==2 else values
    im=bpy.data.images.new(name,width=N,height=N,alpha=True)
    if data:
        im.colorspace_settings.name='Non-Color'
    im.pixels.foreach_set(rgba.ravel())
    im.filepath_raw=str(OUT/'Textures'/(name+'.png'))
    im.file_format='PNG'
    im.save()
    im.pack()
    return im
height_image=image('Grizzly_Brush_Height',height,True)
normal_image=image('Grizzly_Brush_NormalGL',normal*.5+.5,True)
roughness_image=image('Grizzly_Brush_Roughness',np.clip(.82+.035*broad+.02*streak,.6,.96),True)
def paint(name,color):
    modulation=np.clip(1+.10*broad+.035*streak-.055*np.maximum(0,streak-1),.58,1.30)
    rgb=np.clip(np.array(color)[None,None,:]*modulation[:,:,None],0,1)
    # Blender's generated pixel buffer is scene-linear; PNG encoding handles sRGB.
    color_image=image(name+'_BaseColor',rgb)
    mat=bpy.data.materials.new(name)
    mat.use_nodes=True
    nodes,links=mat.node_tree.nodes,mat.node_tree.links
    bsdf=nodes.get('Principled BSDF')
    bsdf.inputs['Roughness'].default_value=.84
    tex=nodes.new('ShaderNodeTexImage')
    tex.image=color_image
    links.new(tex.outputs['Color'],bsdf.inputs['Base Color'])
    rough=nodes.new('ShaderNodeTexImage')
    rough.image=roughness_image
    links.new(rough.outputs['Color'],bsdf.inputs['Roughness'])
    nt=nodes.new('ShaderNodeTexImage')
    nt.image=normal_image
    nm=nodes.new('ShaderNodeNormalMap')
    nm.inputs['Strength'].default_value=.18
    links.new(nt.outputs['Color'],nm.inputs['Color'])
    ht=nodes.new('ShaderNodeTexImage')
    ht.image=height_image
    bump=nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value=.12
    bump.inputs['Distance'].default_value=.009
    links.new(ht.outputs['Color'],bump.inputs['Height'])
    links.new(nm.outputs['Normal'],bump.inputs['Normal'])
    links.new(bump.outputs['Normal'],bsdf.inputs['Normal'])
    return mat

def plain(name,color,roughness=.85):
    mat=bpy.data.materials.new(name)
    mat.diffuse_color=(*color,1)
    mat.use_nodes=True
    p=mat.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value=(*color,1)
    p.inputs['Roughness'].default_value=roughness
    return mat

fur=paint('Grizzly umber brushed coat',(.14,.055,.019))
muzzle=paint('Grizzly ochre muzzle',(.53,.33,.155))
ivory=paint('Grizzly worn ivory claws',(.78,.65,.40))
dark=plain('Grizzly deep umber fur',(.083,.031,.012))
light=plain('Grizzly ochre fur tips',(.22,.10,.034))
ink=plain('Grizzly warm charcoal marks',(.017,.008,.003))
mouth=plain('Grizzly mouth interior',(.025,.004,.004))
tongue=plain('Grizzly muted tongue',(.24,.055,.041))
nose_mat=plain('Grizzly dark nose',(.035,.018,.012),.61)
eye_mat=plain('Grizzly pale amber glare',(.88,.76,.40),.4)
pupil=plain('Grizzly black pupil',(.006,.004,.002),.3)
snow=plain('Grizzly patchy winter snow',(.77,.73,.60),.97)

def move(obj,col=model):
    for old in list(obj.users_collection):
        old.objects.unlink(obj)
    col.objects.link(obj)
    return obj

def ell(name,p,s,mat,rotation=None,segments=28,rings=18,col=model):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=segments,ring_count=rings,location=p)
    obj=move(bpy.context.object,col)
    obj.name=name
    obj.scale=s
    if rotation:
        obj.rotation_euler=rotation
    bpy.ops.object.transform_apply(location=False,rotation=False,scale=True)
    obj.data.materials.append(mat)
    for face in obj.data.polygons:
        face.use_smooth=True
    return obj

def path(name,points,radii,mat,depth=1,sides=3):
    data=bpy.data.curves.new(name,'CURVE')
    data.dimensions='3D'
    data.resolution_u=5
    data.bevel_depth=depth
    data.bevel_resolution=sides
    data.use_fill_caps=True
    spline=data.splines.new('BEZIER')
    spline.bezier_points.add(len(points)-1)
    for point,co,radius in zip(spline.bezier_points,points,radii):
        point.co=co
        point.radius=radius
        point.handle_left_type=point.handle_right_type='AUTO'
    obj=bpy.data.objects.new(name,data)
    model.objects.link(obj)
    bpy.ops.object.select_all(action='DESELECT')
    obj.select_set(True)
    bpy.context.view_layer.objects.active=obj
    bpy.ops.object.convert(target='MESH')
    obj.data.materials.append(mat)
    for face in obj.data.polygons:
        face.use_smooth=True
    return obj

def unify(name,objects,voxel,mat):
    bpy.ops.object.select_all(action='DESELECT')
    for obj in objects:
        obj.select_set(True)
    bpy.context.view_layer.objects.active=objects[0]
    bpy.ops.object.join()
    obj=bpy.context.object
    obj.name=name
    bpy.ops.object.transform_apply(location=True,rotation=True,scale=True)
    obj.data.remesh_voxel_size=voxel
    bpy.ops.object.voxel_remesh()
    smooth=obj.modifiers.new('Sculpted continuous transitions','SMOOTH')
    smooth.factor=.80
    smooth.iterations=4
    bpy.ops.object.modifier_apply(modifier=smooth.name)
    obj.data.materials.clear()
    obj.data.materials.append(mat)
    decimate=obj.modifiers.new('Lookdev topology budget','DECIMATE')
    decimate.ratio=.38
    bpy.ops.object.modifier_apply(modifier=decimate.name)
    for face in obj.data.polygons:
        face.use_smooth=True
    return obj

core=[ell('Barrel ribcage',(0,.12,1.39),(.88,1.24,.91),fur),
      ell('High muscular shoulder hump',(0,-.12,1.90),(.85,.89,.79),fur),
      ell('Rounded hindquarters',(0,1.02,1.20),(.73,.87,.71),fur),
      ell('Short heavy neck',(0,-.77,1.65),(.72,.81,.70),fur),
      ell('Low snarling skull',(0,-1.37,1.83),(.67,.65,.57),fur),
      ell('Upper muzzle foundation',(0,-1.96,1.58),(.42,.43,.23),fur)]
for sign,side in [(-1,'L'),(1,'R')]:
    core += [ell(side+' scapula',(sign*.66,-.24,1.50),(.43,.63,.62),fur),
             ell(side+' upper foreleg',(sign*.83,-.50,1.07),(.40,.47,.57),fur,rotation=(.16,sign*.08,0)),
             ell(side+' heavy forearm',(sign*.95,-.87,.65),(.34,.40,.54),fur),
             ell(side+' oversized forepaw',(sign*.96,-1.17,.23),(.43,.49,.23),fur),
             ell(side+' hind haunch',(sign*.59,.94,.94),(.39,.48,.58),fur),
             ell(side+' hind hock',(sign*.70,1.27,.43),(.25,.30,.40),fur),
             ell(side+' hind paw',(sign*.72,1.06,.17),(.30,.39,.17),fur)]
    for digit in range(5):
        core.append(ell(side+f' fore knuckle {digit}',(sign*.96+(digit-2)*.143,-1.43,.19),(.105,.20,.15),fur,segments=16,rings=12))
body=unify('Grizzly continuous sculpted body',core,.045,fur)
body['asset_role']='primary_sculpt'
bpy.context.view_layer.update()
body_surface=BVHTree.FromObject(body,bpy.context.evaluated_depsgraph_get())

# Bear ears remain rounded; no antlers, armor or borrowed fantasy ornaments.
for sign,side in [(-1,'L'),(1,'R')]:
    ell(side+' rounded ear',(sign*.53,-1.12,2.28),(.23,.15,.25),fur,rotation=(0,sign*.20,0))
    ell(side+' dark ear interior',(sign*.53,-1.248,2.28),(.145,.035,.165),dark)
    ell(side+' cheek ruff',(sign*.47,-1.55,1.53),(.31,.30,.39),fur)
    ell(side+' dark eye socket',(sign*.29,-1.925,1.94),(.22,.073,.105),dark,rotation=(0,-sign*.32,0))
    ell(side+' narrow pale eye',(sign*.29,-1.990,1.954),(.143,.023,.042),eye_mat,rotation=(0,-sign*.32,0))
    ell(side+' small round pupil',(sign*.265,-2.012,1.948),(.021,.012,.030),pupil)
    # Brow tapers down at the inner eye corner for a readable angry silhouette.
    path(side+' scowling brow',[(sign*.10,-1.98,2.006),(sign*.26,-1.98,2.075),(sign*.47,-1.84,2.14)],
         [.045,.080,.012],fur)
ell('Ochre upper muzzle',(0,-2.035,1.57),(.40,.39,.21),muzzle)
ell('Open dark mouth cavity',(0,-2.035,1.345),(.375,.34,.215),mouth)
ell('Lower jaw',(0,-1.98,1.14),(.405,.38,.14),fur)
ell('Ochre lower lip',(0,-2.14,1.20),(.365,.29,.085),muzzle)
ell('Recessed muted tongue',(0,-2.17,1.285),(.205,.17,.030),tongue)
nose_mesh=bpy.data.meshes.new('Trapezoid bear nose')
nose_mesh.from_pydata([(-.23,-2.52,1.74),(.23,-2.52,1.74),(.13,-2.52,1.59),(-.13,-2.52,1.59),
                      (-.20,-2.32,1.74),(.20,-2.32,1.74),(.12,-2.32,1.61),(-.12,-2.32,1.61)],[],
                     [(0,3,2,1),(4,5,6,7),(0,1,5,4),(3,7,6,2),(0,4,7,3),(1,2,6,5)])
nose_mesh.materials.append(nose_mat)
nose=bpy.data.objects.new('Broad trapezoid bear nose',nose_mesh)
model.objects.link(nose)
bevel=nose.modifiers.new('Soft nose corners','BEVEL')
bevel.width=.025
bevel.segments=3
for sign in (-1,1):
    ell('Nostril '+str(sign),(sign*.125,-2.533,1.675),(.050,.012,.028),ink)
    path('Snarl fold '+str(sign),[(sign*.06,-2.38,1.53),(sign*.20,-2.35,1.52),(sign*.34,-2.20,1.57)],
         [.008,.013,.004],ink,sides=1)
    path('Upper canine '+str(sign),[(sign*.285,-2.30,1.47),(sign*.29,-2.40,1.30),(sign*.225,-2.46,1.12)],
         [.060,.045,.002],ivory)
    path('Lower canine '+str(sign),[(sign*.27,-2.35,1.22),(sign*.29,-2.38,1.30),(sign*.24,-2.38,1.39)],
         [.041,.030,.002],ivory)
for index in range(6):
    x=(index-2.5)*.065
    path('Upper incisor '+str(index),[(x,-2.32,1.45),(x,-2.34,1.395)], [.028,.003],ivory,sides=2)
    path('Lower incisor '+str(index),[(x,-2.34,1.24),(x,-2.35,1.30)], [.023,.002],ivory,sides=2)

for sign,side in [(-1,'L'),(1,'R')]:
    for digit in range(5):
        x=sign*.96+(digit-2)*.143
        length=.25-.025*abs(digit-2)
        path(side+f' fore claw {digit}',[(x,-1.57,.22),(x,-1.70,.155),(x,-1.60-length,.045)],
             [.065,.048,.002],ivory)
        x=sign*.72+(digit-2)*.104
        path(side+f' hind claw {digit}',[(x,.79,.16),(x,.68,.115),(x,.59,.045)],
             [.046,.034,.002],ivory,sides=2)

def tuft(name,p,direction,length,width,normal,mat,mark=True):
    p=Vector(p)
    d=Vector(direction).normalized()
    n=Vector(normal).normalized()
    hit,surface_normal,_,distance=body_surface.find_nearest(p)
    if hit is not None:
        p=hit+surface_normal*.018
        n=surface_normal
        tangent=d-n*d.dot(n)
        if tangent.length>.01:
            d=tangent.normalized()
    side=d.cross(n).normalized()
    middle=p+d*length*.48+n*.018
    tip=p+d*length+n*.012
    vertices=[p-side*width*.5,p+side*width*.5,middle+side*width*.34,middle-side*width*.34,
              tip,p+n*.012,middle+n*.028,p-n*.012]
    faces=[(0,1,5),(1,2,6,5),(2,4,6),(4,3,6),(3,0,5,6),(0,7,1),(1,7,2),(2,7,4),(4,7,3),(3,7,0)]
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(vertices,[],faces)
    mesh.materials.append(mat)
    obj=bpy.data.objects.new(name,mesh)
    model.objects.link(obj)
    if mark:
        path(name+' painted fur stroke',[p+n*.018,middle+n*.033,tip-d*.045+n*.012],[.003,.005,.001],dark,sides=0)
    return obj

# Broad fur locks carry the silhouette instead of expensive particle fur.
for sign,side in [(-1,'L'),(1,'R')]:
    for row in range(3):
        for j in range(8):
            angle=-1.10+j*.27
            p=(sign*(.60+row*.055),-.65+math.sin(angle)*.48,1.74+math.cos(angle)*.48-row*.13)
            tuft(side+f' neck lock {row}-{j}',p,(sign*.38,.26,-1),.30+rng.random()*.18,.22,
                 (sign*.8,-.35,.25),fur if (j+row)%3 else light)
    for row in range(3):
        for j in range(5):
            p=(sign*(.88+row*.035),-.44-j*.13,1.25-row*.18)
            tuft(side+f' foreleg lock {row}-{j}',p,(sign*.20,-.10,-1),.24+rng.random()*.12,.18,
                 (sign*.8,-.3,.1),fur if j%2 else dark)
    for j in range(8):
        p=(sign*(.62+.07*math.sin(j)),.42+j*.13,1.60-.035*j)
        tuft(side+f' rump lock {j}',p,(sign*.3,.8,-.6),.32,.23,(sign*.9,.3,.25),fur if j%3 else light)
    for j in range(5):
        tuft(side+f' cheek point {j}',(sign*(.48+j*.018),-1.57,1.78-j*.10),
             (sign*.65,.10,-.75),.22,.15,(sign*.4,-1,.1),fur)
    for j in range(3):
        tuft(side+f' forehead fringe {j}',(sign*(.12+j*.12),-1.86,2.19+j*.015),
             (sign*.15,-.1,-1),.20,.13,(0,-1,.1),fur)
for j in range(11):
    tuft('Broken spine crest '+str(j),(rng.uniform(-.08,.08),-.66+j*.18,2.48-.035*j),
         (rng.uniform(-.15,.15),.9,-.25),.28,.23,(0,0,1),fur if j%3 else light)

# Sparse irregular contour-following pen marks over the uninterrupted sculpt.
guide_collection=bpy.data.collections.new('Coat_Ink_Guides_BAKE_LATER')
scene.collection.children.link(guide_collection)
samples=list(body.data.vertices)
rng.shuffle(samples)
painted=0
for vertex in samples:
    if painted>=320:
        break
    p=vertex.co.copy()
    n=vertex.normal.normalized()
    if p.z<.34 or n.z<-.35 or p.y<-1.90:
        continue
    direction=Vector((.10 if p.x>0 else -.10, .7 if p.y>-.3 else .12,-.75))
    direction=direction-n*direction.dot(n)
    if direction.length<.1:
        continue
    direction.normalize()
    length=rng.uniform(.065,.15)
    points=[]
    for t in (0,.5,1):
        hit,normal,_,_=body_surface.find_nearest(p+direction*length*t)
        points.append(hit+normal*.009)
    obj=path('Coat hand drawn mark '+str(painted),points,[.0007,.0022,.0004],dark,sides=0)
    model.objects.unlink(obj)
    guide_collection.objects.link(obj)
    obj['asset_role']='paint_guide_bake_later'
    painted+=1

# Patchy snow follows the actual sculpt, not a floating white plate.
bpy.context.view_layer.update()
bvh=BVHTree.FromObject(body,bpy.context.evaluated_depsgraph_get())
for label,center,radii in [('Snow shoulder crest',(0,-.02),(.27,.65)),('Snow rear ridge',(.05,.94),(.20,.45)),
                           ('Snow shoulder fleck L',(-.50,-.35),(.14,.17)),('Snow shoulder fleck R',(.53,-.12),(.16,.22))]:
    points=[]
    for i in range(20):
        angle=i/20*math.tau
        radius=rng.uniform(.80,1.08)
        x=center[0]+math.cos(angle)*radii[0]*radius
        y=center[1]+math.sin(angle)*radii[1]*radius
        hit,n,_,_=bvh.ray_cast(Vector((x,y,4)),Vector((0,0,-1)))
        if hit:
            points.append(hit+n*.012)
    if len(points)>=3:
        middle=sum(points,Vector())/len(points)
        hit,n,_,_=bvh.ray_cast(Vector((middle.x,middle.y,4)),Vector((0,0,-1)))
        middle=hit+n*.012
        mesh=bpy.data.meshes.new(label)
        mesh.from_pydata([middle]+points,[],[(0,i+1,(i+1)%len(points)+1) for i in range(len(points))])
        mesh.materials.append(snow)
        obj=bpy.data.objects.new(label,mesh)
        model.objects.link(obj)
        shell=obj.modifiers.new('Thin attached snow crust','SOLIDIFY')
        shell.thickness=.009

for obj in list(model.objects):
    if obj.type=='MESH':
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active=obj
        bpy.ops.object.mode_set(mode='EDIT')
        bpy.ops.mesh.select_all(action='SELECT')
        bpy.ops.uv.smart_project(angle_limit=1.0,island_margin=.02)
        bpy.ops.object.mode_set(mode='OBJECT')

# A native render line pass keeps contour ink off the opaque sculpt surface.
scene.render.use_freestyle=True
line=scene.view_layers[0].freestyle_settings.linesets[0]
if line.linestyle is None:
    line.linestyle=bpy.data.linestyles.new('Grizzly warm ink contour')
line.select_silhouette=True
line.select_border=True
line.select_crease=False
for obj in list(model.objects):
    if obj==body or obj.name.endswith(('rounded ear','cheek ruff')) or 'claw' in obj.name or 'canine' in obj.name:
        outlines.objects.link(obj)
line.select_by_collection=True
line.collection=outlines
line.collection_negation='INCLUSIVE'
line.linestyle.color=(.018,.009,.004)
line.linestyle.thickness=1.1

floor=plain('Warm grey parchment stage',(.31,.285,.235))
bpy.ops.mesh.primitive_plane_add(size=200,location=(0,0,-.025))
ground=move(bpy.context.object,stage)
ground.name='Review ground NOT EXPORT'
ground.data.materials.append(floor)
world=bpy.data.worlds.new('Woodland neutral review studio')
world.use_nodes=True
world.node_tree.nodes['Background'].inputs[0].default_value=(.55,.58,.64,1)
world.node_tree.nodes['Background'].inputs[1].default_value=.42
scene.world=world
def light(name,location,power,color,size):
    data=bpy.data.lights.new(name,'AREA')
    data.energy=power
    data.color=color
    data.shape='DISK'
    data.size=size
    obj=bpy.data.objects.new(name,data)
    stage.objects.link(obj)
    obj.location=location
    obj.rotation_euler=(Vector((0,-.2,1.2))-obj.location).to_track_quat('-Z','Y').to_euler()
light('Warm broad key',(-4,-6,7),950,(1,.85,.65),5)
light('Cool soft fill',(5,-1,5),650,(.73,.84,1),5)
light('Winter rim',(1,5,6),1100,(1,.92,.78),4)
camera_data=bpy.data.cameras.new('Grizzly orthographic review')
camera=bpy.data.objects.new('Grizzly orthographic review',camera_data)
stage.objects.link(camera)
scene.camera=camera
camera_data.type='ORTHO'
camera_data.lens=50
def camera_view(location,target=(0,-.15,1.30),scale=6.9):
    camera.location=location
    camera.rotation_euler=(Vector(target)-camera.location).to_track_quat('-Z','Y').to_euler()
    camera_data.ortho_scale=scale
camera_view((7,-10,6.4))
scene['scope']='Grizzly 3D look-development only; skeleton, animation and engine integration are later stages'
scene['reference']=str(REFERENCE.relative_to(ROOT))
scene['authoring_coordinates']='Z up, -Y forward; engine conversion (x,z,-y)'
scene['suggested_engine_scale']=1.8
scene['outline_scope']='Blender Freestyle review contours; engine outline not implemented'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Woodland_Grizzly_3D_v01.blend'))
report=dict(reference=str(REFERENCE.relative_to(ROOT)),reference_sha256=reference_hash,
            source='Woodland_Grizzly_3D_v01.blend',scope=scene['scope'],runtime_verified=False,
            model_objects=len(model.objects),body_vertices=len(body.data.vertices),materials=len(bpy.data.materials),
            proposed_engine_scale=1.8,body_type='continuous quadruped sculpt, separate articulated jaw and face details')
(OUT/'manifest.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
for label,location,scale in [('quarter',(7,-10,6.4),6.9),('front',(0,-11,4.2),6.4),
                              ('side',(11,-.2,4.1),6.6),('rear',(6,9,5.5),6.6)]:
    camera_view(location,scale=scale)
    scene.render.filepath=str(OUT/'Renders'/(label+'.png'))
    bpy.ops.render.render(write_still=True)
camera_view((3,-8,3.8),target=(0,-1.4,1.75),scale=2.9)
scene.render.filepath=str(OUT/'Renders/face-closeup.png')
bpy.ops.render.render(write_still=True)
scene.render.use_freestyle=False
guide_collection.hide_render=True
clay=plain('Clay structure study',(.38,.35,.30))
scene.view_layers[0].material_override=clay
camera_view((7,-10,6.4))
scene.render.filepath=str(OUT/'Renders/clay-structure.png')
bpy.ops.render.render(write_still=True)
assert hashlib.sha256(REFERENCE.read_bytes()).hexdigest()==reference_hash
print('GRIZZLY_3D_LOOKDEV_CREATED',report,flush=True)
