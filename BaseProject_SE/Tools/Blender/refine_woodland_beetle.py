"""Native Blender beetle modeled after the approved carved-wood concept."""
import sys
import math
import json
from pathlib import Path
import bpy
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as p
p.start('WoodlandBeetle')

def wood(name,color):
    mat=p.material(name,color,roughness=.66)
    ns=mat.node_tree.nodes; ls=mat.node_tree.links
    tex=ns.new('ShaderNodeTexCoord')
    scale=ns.new('ShaderNodeVectorMath'); scale.operation='MULTIPLY'
    scale.inputs[1].default_value=(5,5,.7)
    ls.new(tex.outputs['Generated'],scale.inputs[0])
    noise=next(n for n in ns if n.type=='TEX_NOISE')
    noise.inputs['Scale'].default_value=3.2
    noise.inputs['Detail'].default_value=3
    ls.new(scale.outputs['Vector'],noise.inputs['Vector'])
    bump=next(n for n in ns if n.type=='BUMP')
    bump.inputs['Strength'].default_value=.20
    bump.inputs['Distance'].default_value=.012
    grain=ns.new('ShaderNodeTexWave')
    grain.name='Wavering carved wood grain'
    grain.bands_direction='X'
    grain.inputs['Scale'].default_value=2
    grain.inputs['Distortion'].default_value=3
    grain.inputs['Detail'].default_value=3
    ls.new(scale.outputs['Vector'],grain.inputs['Vector'])
    tones=ns.new('ShaderNodeValToRGB')
    tones.name='Dark grain and exposed wood'
    tones.color_ramp.elements[0].position=.19
    tones.color_ramp.elements[0].color=tuple(c*.47 for c in color)+(1,)
    tones.color_ramp.elements[1].position=.64
    tones.color_ramp.elements[1].color=tuple(c*1.16 for c in color)+(1,)
    ls.new(grain.outputs['Color'],tones.inputs[0])
    shader=ns['Principled BSDF']
    original=shader.inputs['Base Color'].links[0].from_socket
    blend=ns.new('ShaderNodeMixRGB'); blend.blend_type='MIX'
    blend.inputs[0].default_value=.40
    ls.new(original,blend.inputs[1]); ls.new(tones.outputs[0],blend.inputs[2])
    ao=ns.new('ShaderNodeAmbientOcclusion')
    ao.name='Subtle groove and joint shading'
    ao.inputs['Distance'].default_value=.16
    shade=ns.new('ShaderNodeMixRGB'); shade.blend_type='MULTIPLY'
    shade.inputs[0].default_value=.24
    ls.new(blend.outputs[0],shade.inputs[1]); ls.new(ao.outputs['Color'],shade.inputs[2])
    ls.new(shade.outputs[0],shader.inputs['Base Color'])
    chisel=ns.new('ShaderNodeTexVoronoi'); chisel.feature='DISTANCE_TO_EDGE'
    chisel.inputs['Scale'].default_value=17
    ls.new(tex.outputs['Generated'],chisel.inputs['Vector'])
    marks=ns.new('ShaderNodeMixRGB'); marks.inputs[0].default_value=.23
    ls.new(grain.outputs['Fac'],marks.inputs[1]); ls.new(chisel.outputs['Distance'],marks.inputs[2])
    ls.new(marks.outputs[0],bump.inputs['Height'])
    return mat

shell=wood('Dark chestnut carved shell',(.13,.043,.018))
hornmat=wood('Carved horn',(.12,.034,.012))
rim=wood('Worn raised borders',(.17,.059,.022))
joint=wood('Deep shell creases',(.055,.018,.009))
face=wood('Smooth carved face',(.13,.043,.018))
# Keep wood color variation on the face, but no wrinkles or carved grooves.
face_shader=face.node_tree.nodes['Principled BSDF']
for node in face.node_tree.nodes:
    if node.type=='MIX_RGB' and node.blend_type=='MIX':
        node.inputs[0].default_value=.10
for link in list(face_shader.inputs['Normal'].links):
    face.node_tree.links.remove(link)
# Fade horn bump away at its base without changing any horn vertices.
ns=hornmat.node_tree.nodes; ls=hornmat.node_tree.links
coordinate=next(n for n in ns if n.type=='TEX_COORD')
height=ns.new('ShaderNodeSeparateXYZ')
ls.new(coordinate.outputs['Generated'],height.inputs[0])
fade=ns.new('ShaderNodeMapRange')
fade.inputs['From Min'].default_value=.22
fade.inputs['From Max'].default_value=.55
fade.inputs['To Min'].default_value=0
fade.inputs['To Max'].default_value=.20
ls.new(height.outputs['Z'],fade.inputs['Value'])
ls.new(fade.outputs['Result'],next(n for n in ns if n.type=='BUMP').inputs['Strength'])
black=p.material('Polished black eyes',(.003,.002,.002),roughness=.09)
eye_shader=black.node_tree.nodes['Principled BSDF']
for socket_name in ('Base Color','Normal'):
    for link in list(eye_shader.inputs[socket_name].links):
        black.node_tree.links.remove(link)
eye_shader.inputs['Base Color'].default_value=(.003,.002,.002,1)

def bevel(o,width=.035):
    b=o.modifiers.new('Rounded carved edge','BEVEL'); b.width=width; b.segments=3
    o.modifiers.new('Weighted surface normals','WEIGHTED_NORMAL')
    return o

def tube(name,points,radii,mat=hornmat,sides=12):
    return p.tube(name,points,radii,mat,sides)

body=p.ell('Continuous belly',(0,.15,.53),(.68,.96,.31),joint)
head=p.ell('Broad face shell',(0,-.61,.76),(.69,.53,.52),face)
for side in (-1,1):
    # Eye sockets actually cut into the head, with a shallow inset glass surface.
    cutter=p.ell('Temporary socket cutter',(side*.44,-1.015,.77),(.25,.20,.28),joint)
    bpy.context.view_layer.objects.active=head
    mod=head.modifiers.new('Inset eye recess','BOOLEAN'); mod.operation='DIFFERENCE'; mod.object=cutter
    bpy.ops.object.modifier_apply(modifier=mod.name)
    bpy.data.objects.remove(cutter,do_unlink=True)
    p.ell('Large glossy eye',(side*.44,-1.045,.77),(.215,.11,.245),black)
    p.ring('Sculpted eye rim',(side*.44,-1.047,.77),(.235,.267),rim,.022,'XZ')

# Removed the raised mouth border; the existing face surface remains continuous.

# Curved shell panels share one ellipsoidal envelope. Gaps are narrow and closed.
def panel(side,start,end,name):
    verts=[]; faces=[]; rows=12; cols=13
    for i in range(rows):
        lat=start+(end-start)*i/(rows-1)
        for j in range(cols):
            theta=.025+(1.64-.025)*j/(cols-1)
            y=.27+.91*math.sin(lat)
            radial=math.cos(lat)
            x=side*.70*radial*math.sin(theta)
            z=.65+.59*radial*math.cos(theta)
            # Broad sculpted facets with a slight irregularity, not surface noise.
            z+=.007*math.sin(i*2.6+j*1.8)*math.sin(theta)
            verts.append((x,y,z))
    for i in range(rows-1):
        for j in range(cols-1):
            k=i*cols+j
            face=(k,k+1,k+cols+1,k+cols)
            faces.append(face if side>0 else tuple(reversed(face)))
    obj=p.mesh(name,verts,faces,shell,False)
    solid=obj.modifiers.new('Thick shell','SOLIDIFY'); solid.thickness=.045
    bevel(obj,.015)
    return obj

for side in (-1,1):
    panel(side,-.60,.38,'Front elytron panel')
    panel(side,.405,1.49,'Rear elytron panel')

# A single extruded, bevelled silhouette makes the horn continuously branched.
# Coordinates describe four tips: two high inner prongs and two shorter outer ones.
outline=[(-.14,.68),(-.17,.91),(-.125,1.30),(-.16,1.53),(-.29,1.74),
         (-.46,1.90),(-.55,2.10),(-.56,2.23),(-.49,2.25),(-.38,2.13),
         (-.34,2.37),(-.28,2.63),(-.22,2.69),(-.19,2.57),(-.19,2.30),
         (-.13,2.06),(-.04,1.94),(.04,1.95),(.17,2.17),(.31,2.54),
         (.39,2.67),(.45,2.70),(.46,2.60),(.39,2.30),(.52,2.34),
         (.64,2.40),(.68,2.37),(.65,2.25),(.49,2.01),(.29,1.80),
         (.15,1.56),(.13,1.26),(.17,.90),(.14,.68)]
verts=[]
for depth in (-1,1):
    for x,z in outline:
        y=-1.03-.22*math.sin(min(1,max(0,(z-.65)/1.2))*math.pi*.5)
        thickness=.105 if z<1.6 else .065
        verts.append((x,y+depth*thickness,z))
n=len(outline)
faces=[tuple(reversed(range(n))),tuple(range(n,2*n))]
faces += [(i,(i+1)%n,(i+1)%n+n,i+n) for i in range(n)]
horn=bevel(p.mesh('Continuous four pronged V horn',verts,faces,hornmat,False),.055)

# Six clearly separated weight-bearing legs with knee and split toe details.
for side in (-1,1):
    for index,y in enumerate((-.59,.11,.70)):
        a=Vector((side*.52,y,.52))
        b=Vector((side*.78,y-.04,.38))
        c=Vector((side*.87,y-.12,.10))
        p.ell('Leg socket',a,(.135,.14,.13),joint)
        tube('Upper armored leg',[a,a.lerp(b,.40),b],[.115,.14,.105],shell,10)
        p.ell('Inset knee',b,(.105,.105,.095),joint)
        tube('Thick lower leg',[b,b.lerp(c,.45),c],[.095,.105,.065],shell,10)
        foot=p.ell('Broad planted foot',(c.x,c.y-.055,.055),(.11,.16,.055),hornmat)
        for toe in (-1,1):
            tube('Split toe',[(c.x+toe*.045,c.y-.08,.055),
                 (c.x+toe*.048,c.y-.19,.025)],[.033,.004],rim,8)

# Separate review stage; all sculpted geometry lives in the model collection.
p.setup_stage()
scene=bpy.context.scene
scene.cycles.samples=48
scene.render.resolution_x=1200
scene.render.resolution_y=1200
scene.camera.data.ortho_scale=3.8
target=Vector((0,-.05,1.30))
folder=p.ROOT/'Art/Blender/WoodlandBeetle_Carved'
folder.mkdir(parents=True,exist_ok=True)
def view(offset):
    scene.camera.location=target+Vector(offset)
    scene.camera.rotation_euler=(target-scene.camera.location).to_track_quat('-Z','Y').to_euler()
view((3.5,-6,2.7))
scene['scope']='Native mesh visual review; not rigged or game integrated'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(folder/'WoodlandBeetle_Carved.blend'))
for name,offset in [('hero',(3.5,-6,2.7)),('front',(0,-7,1.8)),('side',(7,0,1.7))]:
    view(offset)
    scene.render.filepath=str(folder/(name+'.png'))
    bpy.ops.render.render(write_still=True)
bpy.ops.wm.open_mainfile(filepath=str(folder/'WoodlandBeetle_Carved.blend'))
triangles=0
for obj in bpy.data.collections['Model_WoodlandBeetle'].objects:
    if obj.type!='MESH': continue
    ev=obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    data=ev.to_mesh()
    assert all(math.isfinite(c) for v in data.vertices for c in v.co)
    data.calc_loop_triangles(); triangles+=len(data.loop_triangles)
    ev.to_mesh_clear()
(folder/'manifest.json').write_text(json.dumps(dict(reopened=True,triangles=triangles,
    rigged=False,game_applied=False,materials='Procedural wood color and bump'),indent=2),encoding='utf-8')
print('WOODLAND_BEETLE_NATIVE_OK',triangles,flush=True)

def geometry_snapshot():
    return {obj.name: (sorted(tuple(round(c,6) for c in v.co) for v in obj.data.vertices),
                       tuple(tuple(row) for row in obj.matrix_world))
            for obj in bpy.data.collections['Model_WoodlandBeetle'].objects if obj.type=='MESH'}

refined=geometry_snapshot()
bpy.ops.wm.open_mainfile(filepath=str(p.ROOT/'Art/Blender/WoodlandBeetle/WoodlandBeetle.blend'))
original=geometry_snapshot()
assert set(original)-set(refined)=={'Lower face border'}
assert set(refined)-set(original)==set()
assert all(refined[name]==original[name] for name in refined)
(folder/'geometry_check.json').write_text(json.dumps(dict(
    body_and_horn_unchanged=True,remaining_meshes_identical_within_1e_6=True,
    removed_mesh='Lower face border',mesh_count=len(refined)),indent=2),encoding='utf-8')
print('BODY_AND_HORN_GEOMETRY_IDENTICAL',flush=True)

