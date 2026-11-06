"""Native Blender gatherable art review. Existing game assets are preserved."""
import bpy
import json
import math
import random
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Art/Blender/Gatherables_v01'
(OUT / 'Renders').mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 32
scene.cycles.use_denoising = True
scene.render.resolution_percentage = 100
scene.view_settings.view_transform = 'AgX'
scene.view_settings.look = 'AgX - Medium High Contrast'
scene.view_settings.exposure = -.6
rng = random.Random(71845)
stage = bpy.data.collections.new('Presentation_NOT_EXPORT')
scene.collection.children.link(stage)
groups = []
active = None


def material(name, color, rough=.75, grain=8, bump=.08, metallic=0):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    links = mat.node_tree.links
    shader = nodes.get('Principled BSDF')
    shader.inputs['Roughness'].default_value = rough
    shader.inputs['Metallic'].default_value = metallic
    noise = nodes.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value = grain
    noise.inputs['Detail'].default_value = 3
    ramp = nodes.new('ShaderNodeValToRGB')
    ramp.color_ramp.elements[0].color = tuple(c * .72 for c in color) + (1,)
    ramp.color_ramp.elements[1].color = tuple(min(1, c * 1.2) for c in color) + (1,)
    links.new(noise.outputs['Fac'], ramp.inputs[0])
    links.new(ramp.outputs[0], shader.inputs['Base Color'])
    normal = nodes.new('ShaderNodeBump')
    normal.inputs['Strength'].default_value = bump
    normal.inputs['Distance'].default_value = .035
    links.new(noise.outputs['Fac'], normal.inputs['Height'])
    links.new(normal.outputs[0], shader.inputs['Normal'])
    return mat


leaf = [material('Olive leaf wash ' + str(i), c, grain=12) for i, c in enumerate(
    [(.22,.32,.065), (.34,.44,.10), (.44,.49,.16), (.25,.37,.10)])]
dry = material('Dry straw fibres', (.47,.35,.13), grain=35)
bark = material('Umber bark', (.18,.075,.027), grain=16, bump=.22)
bark_light = material('Raised bark edges', (.28,.135,.055), grain=24)
cut = material('Exposed pale wood', (.55,.36,.16), grain=26)
ink = material('Warm dark hand marks', (.075,.033,.014), grain=20)
clay = material('Damp terracotta clay', (.38,.19,.10), rough=.62, grain=32, bump=.18)
clay_light = material('Dry clay strata', (.53,.30,.17), grain=28)
soil = material('Earth undergrowth', (.13,.11,.055), grain=45, bump=.25)
moss = material('Moss cushions', (.24,.31,.075), grain=55, bump=.2)
stem = material('Ivory mushroom stems', (.68,.56,.35), grain=22)
cap = material('Chestnut mushroom caps', (.34,.105,.035), rough=.58, grain=18, bump=.12)
spots = material('Mushroom pale flecks', (.74,.60,.35), grain=35)
amber = material('Honey amber resin', (.67,.245,.018), rough=.23, grain=7, bump=.03)
amber.node_tree.nodes['Principled BSDF'].inputs['Coat Weight'].default_value = .48
amber.node_tree.nodes['Principled BSDF'].inputs['Subsurface Weight'].default_value = .08
glint = material('Resin warm glints', (.92,.54,.11), rough=.26)


def link(obj, name, mat):
    obj.name = name
    for col in list(obj.users_collection):
        col.objects.unlink(obj)
    (active or stage).objects.link(obj)
    obj.data.materials.append(mat)
    return obj


def ell(name, p, scale, mat, subdiv=2):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=subdiv, radius=1, location=p)
    obj = link(bpy.context.object, name, mat)
    for vertex in obj.data.vertices:
        vertex.co *= 1 + rng.uniform(-.035, .035)
    obj.scale = scale
    for face in obj.data.polygons:
        face.use_smooth = True
    return obj


def tube(name, points, radii, mat, sides=9):
    vertices = []
    for i, point in enumerate(points):
        tangent = Vector(points[min(i + 1, len(points)-1)]) - Vector(points[max(0, i-1)])
        tangent.normalize()
        normal = tangent.cross(Vector((0,0,1)))
        if normal.length < .01:
            normal = tangent.cross(Vector((0,1,0)))
        normal.normalize()
        other = tangent.cross(normal).normalized()
        for j in range(sides):
            angle = j * math.tau / sides
            vertices.append(Vector(point) + radii[i] * (normal*math.cos(angle)+other*math.sin(angle)))
    faces = []
    for i in range(len(points)-1):
        for j in range(sides):
            a = i*sides+j
            b = i*sides+(j+1)%sides
            faces.append((a,b,b+sides,a+sides))
    faces += [tuple(reversed(range(sides))), tuple((len(points)-1)*sides+j for j in range(sides))]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    obj = bpy.data.objects.new(name, mesh)
    (active or stage).objects.link(obj)
    mesh.materials.append(mat)
    for face in mesh.polygons:
        face.use_smooth = True
    return obj


def blade(name, base, angle, height, lean, width, mat):
    radial = Vector((math.cos(angle),math.sin(angle),0))
    lateral = Vector((-math.sin(angle),math.cos(angle),0))
    vertices = []
    centers = []
    for j in range(9):
        t = j / 8
        center = Vector(base) + radial * lean*t*t + Vector((0,0,height*(t-.22*t*t)))
        centers.append(center)
        w = width * math.sin(math.pi*t)**.8 * (1 + rng.uniform(-.08,.08))
        vertices += [center-lateral*w, center+Vector((0,0,.018*math.sin(t*math.pi))), center+lateral*w]
    faces = []
    for j in range(8):
        a=j*3
        faces += [(a,a+3,a+4,a+1),(a+1,a+4,a+5,a+2)]
    mesh=bpy.data.meshes.new(name)
    mesh.from_pydata(vertices,[],faces)
    obj=bpy.data.objects.new(name,mesh)
    active.objects.link(obj)
    mesh.materials.append(mat)
    solid=obj.modifiers.new('Thin living leaf', 'SOLIDIFY')
    solid.thickness=.008
    tube(name+' central vein',centers,[.006*(1-i/10) for i in range(9)],dry,5)
    return obj


def patch():
    ell('Organic earth patch',(0,0,.025),(.67,.46,.055),soil)
    for j in range(5):
        angle=j*2.4
        ell('Soft moss',(.45*math.cos(angle),.32*math.sin(angle),.055),
            (rng.uniform(.08,.15),rng.uniform(.06,.11),.035),moss)


def begin(name):
    global active
    active=bpy.data.collections.new(name)
    scene.collection.children.link(active)
    groups.append(active)


begin('01_PlantFiber')
patch()
for j in range(19):
    angle=j*2.399
    base=(.18*math.cos(angle),.13*math.sin(angle),.055)
    blade('Long fibrous lance leaf',base,angle,rng.uniform(.85,1.48),rng.uniform(.28,.66),rng.uniform(.035,.07),leaf[j%4])
for j in range(8):
    angle=j*2.5
    tube('Loose harvestable dry fibre',[(.05*math.cos(angle),.05*math.sin(angle),.06),
         (.25*math.cos(angle),.25*math.sin(angle),.40),(.44*math.cos(angle),.44*math.sin(angle),.55)],
         [.007,.006,.001],dry,5)

begin('02_FallenTwig')
patch()
for j in range(3):
    z=.10+j*.06
    y=(j-1)*.22
    points=[(-.58,y-.06,z),(-.20,y,z+.03),(.18,y+.04,z+.02),(.64,y+.16,z+.07)]
    tube('Naturally crooked fallen branch',points,[.075,.068,.055,.035],bark,12)
    tube('Forked side branch',[points[1],(-.05,y+.22,z+.09),(.12,y+.40,z+.13)],[.045,.028,.012],bark,9)
    for k in range(3):
        tube('Broken end growth ring '+str(k),[
            (-.586,y-.06+.018*(k+1)*math.cos(a*math.tau/24),z+.018*(k+1)*math.sin(a*math.tau/24))
            for a in range(25)],[.003]*25,cut,5)
    for k in range(4):
        tube('Raised broken bark grain',[(-.48,y-.045+k*.019,z+.06),(-.17,y+.01+k*.019,z+.09),
             (.17,y+.05+k*.019,z+.073),(.50,y+.14+k*.019,z+.10)],[.007,.009,.006,.001],bark_light,5)
ell('Fresh pale snapped wood',(-.585,-.28,.10),(.008,.064,.060),cut)

begin('03_ClayDeposit')
patch()
clay_body=ell('Low irregular clay deposit',(0,0,.11),(.60,.42,.17),clay,3)
for vertex in clay_body.data.vertices:
    if vertex.co.z > 0:
        vertex.co.z -= .42*math.exp(-((vertex.co.x+.12)**2+(vertex.co.y+.12)**2)/.24)
        vertex.co.x *= 1+.07*math.sin(vertex.co.y*9)
bpy.context.view_layer.update()
clay_surface=BVHTree.FromPolygons([clay_body.matrix_world@v.co for v in clay_body.data.vertices],
                                 [list(f.vertices) for f in clay_body.data.polygons])
for j in range(3):
    angle=j*2.4
    ell('Soft exposed clay lump',(.32*math.cos(angle),.23*math.sin(angle),.14),(.22,.16,.065),clay if j%2 else clay_light)
for j in range(6):
    angle=j*2.399
    points=[]
    for k in range(6):
        radius=.12+k*.055
        a=angle+.12*math.sin(k*2+j)
        x=radius*math.cos(a)
        y=radius*.64*math.sin(a)
        hit,_,_,_=clay_surface.ray_cast(Vector((x,y,2)),Vector((0,0,-1)))
        if hit is not None:
            points.append(hit+Vector((0,0,.003)))
    if len(points)>2:
        tube('Fine branching clay fissure',points,[.0025]*len(points),ink,5)
for j in range(3):
    tube('Sediment seam',[(-.42,-.26+j*.025,.10+j*.035),(0,-.37+j*.025,.10+j*.035),
         (.39,-.28+j*.025,.10+j*.035)],[.006,.008,.002],clay_light,6)

begin('04_MushroomPatch')
patch()
for index,(x,y,size) in enumerate([(-.22,.06,1),(.29,.13,.72),(.08,-.25,.48),(-.42,-.19,.35)]):
    height=.65*size
    tube('Bent ivory mushroom stem',[(x,y,.05),(x-.04*size,y,.3*size),(x+.035*size,y,height)],
         [.105*size,.075*size,.09*size],stem,16)
    verts=[]
    rings=12
    sides=40
    for row in range(rings+1):
        t=row/rings
        radius=.40*size*math.sin(t*math.pi*.53)
        z=height+.23*size*math.cos(t*math.pi*.53)
        for j in range(sides):
            angle=j*math.tau/sides
            verts.append((x+radius*math.cos(angle),y+radius*math.sin(angle),z+.012*size*math.sin(angle*5+t)))
    faces=[]
    for row in range(rings):
        for j in range(sides):
            a=row*sides+j
            b=row*sides+(j+1)%sides
            faces.append((a,b,b+sides,a+sides))
    mesh=bpy.data.meshes.new('Sculpted domed cap')
    mesh.from_pydata(verts,[],faces)
    mesh.materials.append(cap)
    obj=bpy.data.objects.new('Chestnut mushroom cap',mesh)
    active.objects.link(obj)
    solid=obj.modifiers.new('Soft rolled cap rim','SOLIDIFY')
    solid.thickness=.027*size
    for face in mesh.polygons:
        face.use_smooth=True
    for j in range(24):
        angle=j*math.tau/24
        tube('Radial underside gill',[(x+.10*size*math.cos(angle),y+.10*size*math.sin(angle),height-.015*size),
             (x+.37*size*math.cos(angle),y+.37*size*math.sin(angle),height-.03*size)],
             [.004*size,.002*size],stem,4)
    for j in range(11):
        angle=j*2.399
        radius=(.08+.026*j)*size
        z=height+.23*size*math.sqrt(max(0,1-(radius/(.40*size))**2))
        ell('Irregular pale cap fleck',(x+radius*math.cos(angle),y+radius*math.sin(angle),z+.006),
            (.027*size,.018*size,.005*size),spots,1)

begin('05_ResinSource')
patch()
tube('Old resin-bearing broken trunk',[(0,0,.04),(-.04,.015,.50),(.015,0,1.10),(.06,.015,1.42)],
     [.27,.24,.20,.16],bark,18)
tube('Broken branch spur',[(.03,0,.8),(.31,.05,1.03),(.42,.05,1.12)],[.10,.07,.045],bark,10)
ell('Pale broken trunk crown',(.06,.015,1.42),(.15,.145,.018),cut)
for j in range(15):
    angle=j*math.tau/15
    tube('Raised bark ridge',[(.265*math.cos(angle),.265*math.sin(angle),.10),
         (-.04+.245*math.cos(angle),.015+.245*math.sin(angle),.50),
         (.015+.20*math.cos(angle),.20*math.sin(angle),1.10),
         (.06+.16*math.cos(angle),.015+.16*math.sin(angle),1.40)],
         [.012,.018,.012,.006],bark_light if j%3 else ink,6)
ell('Exposed amber wound',(0,-.245,.80),(.13,.025,.30),cut)
for j,(x,z,scale) in enumerate([(-.05,.98,.10),(.04,.77,.115),(-.01,.56,.09),(.12,.34,.06)]):
    ell('Heavy golden resin bead',(x,-.286,z),(scale,.07,scale*1.5),amber,3)
    tube('Viscous resin run',[(x,-.277,z+.16),(x-.01,-.29,z+.08),(x,-.294,z)],
         [.012,.018,scale*.70],amber,10)
    ell('Small resin glint',(x-.025,-.35,z+.04),(.012,.006,.035),glint)

# Each asset is isolated in its own collection. Presentation layout is saved separately from game export.
active=None
floor=material('Warm parchment stage',(.38,.35,.28),grain=4,bump=.03)
bpy.ops.mesh.primitive_plane_add(size=200)
ground=link(bpy.context.object,'Review stage only',floor)
ground.location.z=-.06
camera_data=bpy.data.cameras.new('Review orthographic camera')
camera=bpy.data.objects.new('Review orthographic camera',camera_data)
stage.objects.link(camera)
scene.camera=camera
camera_data.type='ORTHO'
world=bpy.data.worlds.new('Soft woodland studio')
world.use_nodes=True
world.node_tree.nodes['Background'].inputs[0].default_value=(.7,.75,.82,1)
world.node_tree.nodes['Background'].inputs[1].default_value=.3
scene.world=world
for name,position,power,color,size in [('Warm key',(-3,-5,8),850,(1,.86,.66),7),
                                      ('Soft fill',(5,-1,6),600,(.78,.86,1),6),
                                      ('Rim',(0,4,7),850,(1,.91,.73),5)]:
    data=bpy.data.lights.new(name,'AREA')
    data.energy=power
    data.color=color
    data.size=size
    obj=bpy.data.objects.new(name,data)
    stage.objects.link(obj)
    obj.location=position
    obj.rotation_euler=(-obj.location).to_track_quat('-Z','Y').to_euler()


def view(target, scale):
    camera.location=Vector(target)+Vector((0,-9,7))
    camera.rotation_euler=(Vector(target)-camera.location).to_track_quat('-Z','Y').to_euler()
    camera_data.ortho_scale=scale


labels=['식물 섬유','나뭇가지','점토','버섯','수지']
font=bpy.data.fonts.load('C:/Windows/Fonts/malgun.ttf')
label_mat=material('Warm charcoal labels',(.085,.065,.035),bump=0)
for i,col in enumerate(groups):
    shift=(i-2)*2.05
    for obj in col.objects:
        obj.location.x+=shift
    text=bpy.data.curves.new(labels[i],'FONT')
    text.body=labels[i]
    text.font=font
    text.align_x='CENTER'
    text.size=.23
    obj=bpy.data.objects.new('Label '+labels[i],text)
    stage.objects.link(obj)
    obj.location=(shift,-.92,.03)
    obj.rotation_euler=(math.radians(51),0,0)
    text.materials.append(label_mat)
font.pack()
view((0,0,.48),11.3)
scene.render.resolution_x=2000
scene.render.resolution_y=650
scene['scope']='Native 3D art review only; user approval before game replacement'
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'Woodland_Gatherables_v01.blend'))
scene.render.filepath=str(OUT/'Renders/01_gatherables_comparison.png')
bpy.ops.render.render(write_still=True)
for i,col in enumerate(groups):
    for other in groups:
        other.hide_render=other!=col
    for obj in stage.objects:
        if obj.type=='FONT':
            obj.hide_render=True
    view(((i-2)*2.05,0,.63),2.25)
    scene.render.resolution_x=scene.render.resolution_y=650
    scene.render.filepath=str(OUT/'Renders'/(col.name+'.png'))
    bpy.ops.render.render(write_still=True)

bpy.ops.wm.open_mainfile(filepath=str(OUT/'Woodland_Gatherables_v01.blend'))
report={}
# The previous collection handles were invalidated by reopening; use stable names.
for name in ['01_PlantFiber','02_FallenTwig','03_ClayDeposit','04_MushroomPatch','05_ResinSource']:
    col=bpy.data.collections[name]
    vertices=0
    triangles=0
    for obj in col.objects:
        assert obj.type=='MESH'
        evaluated=obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        evaluated.data.calc_loop_triangles()
        vertices+=len(evaluated.data.vertices)
        triangles+=len(evaluated.data.loop_triangles)
        assert all(math.isfinite(c) for vertex in evaluated.data.vertices for c in vertex.co)
        assert len(obj.data.materials)>0
    report[name]=dict(objects=len(col.objects),vertices=vertices,triangles=triangles)
report['scope']='Blender look development; not exported or applied to game'
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print('GATHERABLES_NATIVE_REVIEW_OK',report,flush=True)
