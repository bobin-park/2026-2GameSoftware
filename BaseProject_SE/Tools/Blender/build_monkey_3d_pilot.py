"""Native volumetric monkey pilot; references MonkeyParts idle/walk, no sprite cards."""
import bpy
import math
import json
from pathlib import Path
from mathutils import Vector
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Art/Blender/Monkey3D_v01'
OUT.mkdir(parents=True, exist_ok=True)
(OUT / 'Renders').mkdir(exist_ok=True)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 32
scene.render.resolution_x = 1000
scene.render.resolution_y = 1000
scene.render.resolution_percentage = 100
scene.world.color = (.23, .23, .23)
scene.view_settings.view_transform = 'AgX'

# Packed UV maps: layered irregular brush grain, matching warm brown body/tail.
rng = np.random.default_rng(71)
n = 512
y, x = np.mgrid[0:n, 0:n] / n
grain = (.45*np.sin(x*73+y*29) * np.sin(y*101-x*9)
         + .24*np.sin(x*211+y*41) + rng.normal(0,.12,(n,n)))
maps = {}
for name, rgb in [('Fur', (.48,.18,.075)), ('Cream', (.88,.65,.37)),
                  ('Palm', (.105,.065,.043))]:
    pixels = np.ones((n,n,4), dtype=np.float32)
    pixels[:,:,:3] = np.clip(np.array(rgb)[None,None,:] * (1+grain[:,:,None]*.15),0,1)
    im = bpy.data.images.new(name+'_BrushColor', width=n, height=n)
    im.pixels.foreach_set(pixels.ravel())
    im.filepath_raw = str(OUT/(name+'_BaseColor.png'))
    im.file_format = 'PNG'
    im.save()
    im.pack()
    maps[name] = im

def material(name, color, image=None):
    m = bpy.data.materials.new(name)
    m.diffuse_color = (*color,1)
    m.use_nodes = True
    p = m.node_tree.nodes.get('Principled BSDF')
    p.inputs['Base Color'].default_value = (*color,1)
    p.inputs['Roughness'].default_value = .83
    if image:
        tex = m.node_tree.nodes.new('ShaderNodeTexImage')
        tex.image = image
        m.node_tree.links.new(tex.outputs['Color'],p.inputs['Base Color'])
        noise = m.node_tree.nodes.new('ShaderNodeTexNoise')
        noise.inputs['Scale'].default_value = 48
        bump = m.node_tree.nodes.new('ShaderNodeBump')
        bump.inputs['Strength'].default_value = .06
        bump.inputs['Distance'].default_value = .005
        m.node_tree.links.new(noise.outputs['Fac'],bump.inputs['Height'])
        m.node_tree.links.new(bump.outputs['Normal'],p.inputs['Normal'])
    return m

fur = material('Warm hand-brushed fur',(.48,.18,.075),maps['Fur'])
cream = material('Warm parchment skin',(.88,.65,.37),maps['Cream'])
dark = material('Dark umber hands feet',(.105,.065,.043),maps['Palm'])
ink = material('Soft charcoal ink',(.012,.008,.005))
white = material('Ivory eyes',(.96,.91,.76))
parts = []
def ell(name, loc, scale, mat, bone='chest'):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=16, location=loc)
    ob = bpy.context.object
    ob.name = name
    ob.scale = scale
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    ob.data.materials.append(mat)
    for p in ob.data.polygons: p.use_smooth = True
    parts.append((ob,bone))
    return ob

def tube(name, points, radius, mat, bone):
    cu = bpy.data.curves.new(name,'CURVE')
    cu.dimensions = '3D'
    cu.resolution_u = 12
    cu.bevel_depth = radius
    cu.bevel_resolution = 3
    sp = cu.splines.new('BEZIER')
    sp.bezier_points.add(len(points)-1)
    for b, co in zip(sp.bezier_points,points):
        b.co = co
        b.handle_left_type = b.handle_right_type = 'AUTO'
    if name.startswith('Crown tuft'):
        sp.bezier_points[-1].radius = .025
    ob = bpy.data.objects.new(name,cu)
    scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    bpy.ops.object.convert(target='MESH')
    ob.select_set(False)
    ob.data.materials.append(mat)
    for p in ob.data.polygons: p.use_smooth = True
    parts.append((ob,bone))
    return ob

# Blender Z-up authoring. Forward is -Y; export conversion deferred to engine stage.
ell('Pear shaped torso',(0,0,1.18),(.36,.28,.52),fur)
ell('Cream belly',(0,-.245,1.18),(.22,.068,.34),cream)
ell('Large round head',(0,-.015,2.02),(.51,.37,.49),fur,'head')
for s in [-1,1]:
    ell('Ear outer',(.53*s,0,2.00),(.235,.13,.215),fur,'head')
    ell('Ear inner',(.55*s,-.105,2.00),(.155,.044,.145),cream,'head')
    ell('Face temple',(.15*s,-.329,2.07),(.24,.085,.31),cream,'head')
ell('Muzzle',(0,-.365,1.89),(.27,.14,.19),cream,'head')
for s in [-1,1]:
    ell('Eye ink rim',(.173*s,-.403,2.11),(.102,.044,.137),ink,'head')
    ell('Eye ivory',(.173*s,-.431,2.115),(.083,.025,.113),white,'head')
    ell('Pupil',(.173*s+.018,-.455,2.105),(.043,.017,.064),ink,'head')
    ell('Eye glint',(.173*s+.005,-.471,2.14),(.014,.009,.019),white,'head')
    tube('Expressive eyebrow',[(s*.09,-.41,2.31),(s*.16,-.421,2.34),(s*.22,-.395,2.32)],.017,ink,'head')
ell('Nose',(0,-.506,1.98),(.068,.035,.043),ink,'head')
tube('Small curious mouth',[(-.055,-.487,1.823),(0,-.51,1.811),(.057,-.481,1.833)],.012,ink,'head')
for s, side in [(-1,'L'),(1,'R')]:
    ell('Shoulder '+side,(s*.29,0,1.49),(.14,.13,.17),fur,'arm_'+side)
    tube('Arm '+side,[(s*.29,0,1.52),(s*.44,-.015,1.27),(s*.48,-.08,1.02)],.106,fur,'arm_'+side)
    ell('Hand '+side,(s*.48,-.08,.98),(.125,.12,.145),dark,'arm_'+side)
    for j in range(3):
        tube('Finger crease',[(s*.48+(j-1)*.052,-.194,.98),(s*.48+(j-1)*.052,-.189,.93)],.008,ink,'arm_'+side)
    tube('Leg '+side,[(s*.20,.025,.87),(s*.23,.015,.57),(s*.24,-.04,.25)],.137,fur,'leg_'+side)
    ell('Hip '+side,(s*.20,.025,.82),(.15,.15,.19),fur,'leg_'+side)
    ell('Ankle '+side,(s*.24,-.04,.28),(.138,.14,.15),fur,'leg_'+side)
    ell('Foot '+side,(s*.24,-.13,.12),(.17,.255,.12),dark,'leg_'+side)
tailpts = [(0,.21,.94),(.02,.49,.83),(.06,.78,.84),(.10,1.02,1.03),
           (.11,1.11,1.35),(.11,1.07,1.62),(.11,.92,1.76),(.11,.75,1.71),(.11,.71,1.56)]
tail = tube('Continuous curled tail',tailpts,.065,fur,'tail_0')
ell('Cream tail tip',tailpts[-1],(.067,.068,.083),cream,'tail_3')
for j in range(4):
    start = (-.16+j*.105,.01,2.43)
    tube('Crown tuft '+str(j),[start,(start[0]-.025,.005,2.55),(start[0]-.10,.025,2.64-j*.025)],.028,fur,'head')

# Editable skeletal pilot; limbs rigid-segment weighted, tail smoothly weighted.
armdata = bpy.data.armatures.new('Monkey skeleton')
rig = bpy.data.objects.new('Monkey_Rig',armdata)
scene.collection.objects.link(rig)
bpy.context.view_layer.objects.active = rig
rig.select_set(True)
bpy.ops.object.mode_set(mode='EDIT')
def bone(name, head, end, parent=None):
    b = armdata.edit_bones.new(name)
    b.head, b.tail = head, end
    if parent: b.parent = armdata.edit_bones[parent]
bone('root',(0,0,0),(0,0,.3))
bone('chest',(0,0,.85),(0,0,1.65),'root')
bone('head',(0,0,1.65),(0,0,2.3),'chest')
for s,side in [(-1,'L'),(1,'R')]:
    bone('arm_'+side,(s*.29,0,1.52),(s*.48,-.08,.98),'chest')
    bone('leg_'+side,(s*.20,.025,.87),(s*.24,-.04,.25),'root')
for j in range(4):
    bone('tail_'+str(j),tailpts[j*2],tailpts[j*2+2],'root' if j==0 else 'tail_'+str(j-1))
bpy.ops.object.mode_set(mode='OBJECT')
rig.select_set(False)
for ob, bn in parts:
    if ob == tail:
        groups = [ob.vertex_groups.new(name='tail_'+str(j)) for j in range(4)]
        centers = [Vector(tailpts[j*2+1]) for j in range(4)]
        for v in ob.data.vertices:
            ds = np.array([1/max((v.co-c).length,.03)**4 for c in centers])
            ds /= ds.sum()
            for g,w in zip(groups,ds):
                if w>.001: g.add([v.index],float(w),'REPLACE')
    else:
        g = ob.vertex_groups.new(name=bn)
        g.add(list(range(len(ob.data.vertices))),1,'REPLACE')
    mod = ob.modifiers.new('Skeletal deformation','ARMATURE')
    mod.object = rig
    # Curve meshes need explicit UVs for native brush maps.
    if not ob.data.uv_layers:
        uv = ob.data.uv_layers.new(name='BrushUV')
        for p in ob.data.polygons:
            for li in p.loop_indices:
                v = ob.data.vertices[ob.data.loops[li].vertex_index].co
                uv.data[li].uv = (v.x*.7+.5,v.z*.5)

for clip in ['Idle','Walk']:
    rig.animation_data_create()
    rig.animation_data.action = bpy.data.actions.new('Monkey_'+clip)
    for frame in range(1,26):
        t = (frame-1)/24*2*math.pi
        for p in rig.pose.bones:
            p.rotation_mode = 'XYZ'
            p.rotation_euler = (0,0,0)
            p.location = (0,0,0)
        rig.pose.bones['chest'].location.z = .012*math.sin(t) if clip=='Idle' else .018*(1-math.cos(2*t))
        if clip=='Walk':
            for s,side in [(-1,'L'),(1,'R')]:
                rig.pose.bones['leg_'+side].rotation_euler.x = s*.29*math.sin(t)
                rig.pose.bones['arm_'+side].rotation_euler.x = -s*.34*math.sin(t)
        for j in range(4):
            rig.pose.bones['tail_'+str(j)].rotation_euler.z = .025*math.sin(t-j*.45)
        for p in rig.pose.bones:
            p.keyframe_insert('rotation_euler',frame=frame)
            p.keyframe_insert('location',frame=frame)
    rig.animation_data.action.use_fake_user = True
scene.render.fps = 24
scene.frame_start,scene.frame_end = 1,24
rig.animation_data.action = bpy.data.actions['Monkey_Idle']
scene.frame_set(1)

ground = material('Olive studio',(.20,.235,.12))
bpy.ops.mesh.primitive_plane_add(size=200)
stage = bpy.context.object
stage.name = 'Preview ground only'
stage.data.materials.append(ground)
def area(name,loc,power,size):
    bpy.ops.object.light_add(type='AREA',location=loc)
    o=bpy.context.object
    o.name=name
    o.data.energy=power
    o.data.shape='DISK'
    o.data.size=size
    o.rotation_euler=(Vector((0,0,1.3))-o.location).to_track_quat('-Z','Y').to_euler()
area('Warm key',(-3,-4,6),650,4)
area('Soft fill',(4,-2,3),280,3)
area('Rim',(1,4,5),700,3)
bpy.ops.object.camera_add(location=(4,-7,3.7))
cam=bpy.context.object
scene.camera=cam
cam.data.type='ORTHO'
cam.data.ortho_scale=3.55
def render(name,loc,action='Monkey_Idle',frame=1):
    cam.location=loc
    cam.rotation_euler=(Vector((0,.12,1.32))-cam.location).to_track_quat('-Z','Y').to_euler()
    rig.animation_data.action=bpy.data.actions[action]
    scene.frame_set(frame)
    scene.render.filepath=str(OUT/'Renders'/name)
    bpy.ops.render.render(write_still=True)
render('01_front_quarter.png',(4,-7,3.7))
render('02_side.png',(7,-.5,3.1))
render('03_rear_quarter.png',(-4,7,3.7))
render('04_walk_contact.png',(4,-7,3.7),'Monkey_Walk',7)
render('05_walk_opposite.png',(4,-7,3.7),'Monkey_Walk',19)
rig.animation_data.action=bpy.data.actions['Monkey_Idle']
scene.frame_set(1)
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Woodland_Monkey_3D_v01.blend'))
report={'representation':'volumetric mesh, no billboard', 'bones':len(armdata.bones),
        'mesh_objects':len(parts),'vertices':sum(len(o.data.vertices) for o,b in parts),
        'actions':['Monkey_Idle','Monkey_Walk'],'frames':24,
        'scope':'Blender visual pilot only; segmented limb weights, not production retopology',
        'references':['MonkeyParts/body-motion.png','MonkeyParts/tail-parts.png'],
        'runtime_integrated':False}
(OUT/'manifest.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
print('MONKEY_PILOT_COMPLETE',json.dumps(report))
