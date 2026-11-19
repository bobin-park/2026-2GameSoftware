"""Modify the saved chibi beetle: volumetric horn, articulated legs, chitin and GN hairs."""
import bpy
import math
import random
import json
from pathlib import Path
from mathutils import Vector

ROOT=Path(__file__).resolve().parents[2]
SOURCE=ROOT/'Art/Blender/WoodlandBeetle_Smooth/WoodlandBeetle_Smooth.blend'
OUT=ROOT/'Art/Blender/JapaneseBeetle_Chitin'
OUT.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
model=bpy.data.collections['Model_WoodlandBeetle']
scene=bpy.context.scene
rng=random.Random(1511)

def snapshot(obj):
    return (tuple(tuple(v.co) for v in obj.data.vertices),tuple(tuple(r) for r in obj.matrix_world))

preserved={o.name:snapshot(o) for o in model.objects if
           o.name.startswith(('Continuous belly','Broad face shell','Embedded glossy sphere eye',
                              'Front elytron panel','Rear elytron panel'))}
lighting={o.name:(tuple(tuple(r) for r in o.matrix_world),o.data.energy) for o in scene.objects if o.type=='LIGHT'}
camera_matrix=scene.camera.matrix_world.copy()

def chitin():
    mat=bpy.data.materials.new('Mahogany chitin — organic microstructure')
    mat.use_nodes=True
    n=mat.node_tree.nodes; l=mat.node_tree.links
    bs=n['Principled BSDF']
    bs.inputs['Coat Weight'].default_value=.4
    bs.inputs['Coat Roughness'].default_value=.20
    bs.inputs['Subsurface Weight'].default_value=.035
    bs.inputs['Subsurface Radius'].default_value=(1,.28,.12)
    bs.inputs['Subsurface Scale'].default_value=.025
    coord=n.new('ShaderNodeTexCoord')
    noise=n.new('ShaderNodeTexNoise'); noise.name='Organic chestnut mottling'
    noise.inputs['Scale'].default_value=5; noise.inputs['Detail'].default_value=4
    l.new(coord.outputs['Generated'],noise.inputs['Vector'])
    ramp=n.new('ShaderNodeValToRGB'); ramp.name='Near black to reddish mahogany'
    ramp.color_ramp.elements[0].position=.2
    ramp.color_ramp.elements[0].color=(.009,.002,.001,1)
    ramp.color_ramp.elements[1].position=.82
    ramp.color_ramp.elements[1].color=(.17,.028,.009,1)
    mid=ramp.color_ramp.elements.new(.51); mid.color=(.047,.007,.003,1)
    l.new(noise.outputs['Fac'],ramp.inputs[0]); l.new(ramp.outputs[0],bs.inputs['Base Color'])
    rough=n.new('ShaderNodeMapRange'); rough.name='Roughness 0.18 to 0.35'
    rough.inputs['To Min'].default_value=.18; rough.inputs['To Max'].default_value=.35
    l.new(noise.outputs['Fac'],rough.inputs['Value']); l.new(rough.outputs['Result'],bs.inputs['Roughness'])
    pores=n.new('ShaderNodeTexVoronoi'); pores.name='Fine shell pores'
    pores.inputs['Scale'].default_value=170
    l.new(coord.outputs['Generated'],pores.inputs['Vector'])
    fine=n.new('ShaderNodeTexNoise'); fine.name='Fine organic grain'
    fine.inputs['Scale'].default_value=95; fine.inputs['Detail'].default_value=2
    l.new(coord.outputs['Generated'],fine.inputs['Vector'])
    mix=n.new('ShaderNodeMixRGB'); mix.blend_type='MULTIPLY'; mix.inputs[0].default_value=.65
    l.new(pores.outputs['Distance'],mix.inputs[1]); l.new(fine.outputs['Fac'],mix.inputs[2])
    bump=n.new('ShaderNodeBump'); bump.inputs['Strength'].default_value=.17
    bump.inputs['Distance'].default_value=.004
    l.new(mix.outputs[0],bump.inputs['Height']); l.new(bump.outputs[0],bs.inputs['Normal'])
    return mat

shell=chitin()
eye=bpy.data.materials.new('Wet black eyes'); eye.use_nodes=True
bs=eye.node_tree.nodes['Principled BSDF']
bs.inputs['Base Color'].default_value=(.001,.001,.001,1)
bs.inputs['Roughness'].default_value=.05
bs.inputs['Coat Weight'].default_value=.35
for obj in list(model.objects):
    if obj.type!='MESH': continue
    if obj.name.startswith(('Continuous four pronged','Leg socket','Upper armored leg',
                            'Inset knee','Thick lower leg','Broad planted foot','Split toe')):
        bpy.data.objects.remove(obj,do_unlink=True)
    else:
        obj.data.materials.clear()
        obj.data.materials.append(eye if obj.name.startswith('Embedded glossy sphere eye') else shell)

def mesh(name,verts,faces,material=shell):
    data=bpy.data.meshes.new(name); data.from_pydata(verts,[],faces); data.update()
    obj=bpy.data.objects.new(name,data); model.objects.link(obj)
    data.materials.append(material)
    for f in data.polygons: f.use_smooth=True
    return obj

def sweep(name,points,radii,sides=12,ridge=0,sub=1):
    pts=list(map(Vector,points)); verts=[]; faces=[]
    for i,(point,radius) in enumerate(zip(pts,radii)):
        tangent=(pts[min(i+1,len(pts)-1)]-pts[max(0,i-1)]).normalized()
        front=Vector((0,-1,0)); front-=tangent*front.dot(tangent)
        if front.length<.01: front=Vector((1,0,0))
        front.normalize(); across=tangent.cross(front).normalized()
        for k in range(sides):
            a=k*math.tau/sides
            r=radius*(1+ridge*math.cos(3*a))
            verts.append(point+r*(math.cos(a)*front+math.sin(a)*across))
    for i in range(len(pts)-1):
        for k in range(sides):
            a=i*sides+k; b=i*sides+(k+1)%sides
            faces.append((a,b,b+sides,a+sides))
    faces += [tuple(reversed(range(sides))),tuple((len(pts)-1)*sides+k for k in range(sides))]
    obj=mesh(name,verts,faces)
    if sub:
        mod=obj.modifiers.new('Smooth sculpted segment','SUBSURF'); mod.levels=sub
    return obj

# Rounded triangular cross-sections face the central ridge forward.
hornparts=[]
hornparts.append(sweep('Horn main ridge',[(0,-1.02,.73),(0,-1.09,.85),(0,-1.22,1.10),
    (0,-1.29,1.36),(0,-1.30,1.61),(0,-1.30,1.76)], [.16,.20,.19,.165,.15,.14],18,.22,0))
for s in (-1,1):
    hornparts.append(sweep('Horn primary fork',[(0,-1.30,1.62),(s*.13,-1.30,1.83),
        (s*.27,-1.28,2.04),(s*.32,-1.24,2.28),(s*.35,-1.20,2.49),
        (s*.39,-1.19,2.66)], [.15,.155,.135,.10,.058,.006],18,.20,0))
    hornparts.append(sweep('Horn outer tapered prong',[(s*.20,-1.29,1.96),(s*.35,-1.26,2.09),
        (s*.50,-1.23,2.23),(s*.60,-1.20,2.38)], [.125,.11,.065,.006],18,.18,0))
bpy.ops.object.select_all(action='DESELECT')
for obj in hornparts: obj.select_set(True)
bpy.context.view_layer.objects.active=hornparts[0]
bpy.ops.object.join()
horn=bpy.context.object; horn.name='Sculpted volumetric four pronged horn'
remesh=horn.modifiers.new('Fuse organic branch junctions','REMESH')
remesh.mode='VOXEL'; remesh.voxel_size=.018; remesh.use_smooth_shade=True
bpy.ops.object.modifier_apply(modifier=remesh.name)
smooth=horn.modifiers.new('Relax branch junctions','SMOOTH'); smooth.factor=.55; smooth.iterations=4
bpy.ops.object.modifier_apply(modifier=smooth.name)
sub=horn.modifiers.new('Subdivision quad surface','SUBSURF'); sub.levels=1

hairpoints=[]; hairrot=[]; hairlength=[]
def hair(point,direction,length):
    hairpoints.append(tuple(point))
    hairrot.append(tuple(Vector(direction).normalized().to_track_quat('Z','Y').to_euler()))
    hairlength.append(length)

for s in (-1,1):
    for index,y in enumerate((-.59,.11,.70)):
        a=Vector((s*.52,y,.52)); b=Vector((s*.78,y-.04,.38)); c=Vector((s*.87,y-.12,.10))
        sweep('Coxa %s %s'%(s,index),[a,a.lerp(b,.18),a.lerp(b,.3)],[.09,.11,.085])
        sweep('Tapered femur',[a.lerp(b,.17),a.lerp(b,.35),a.lerp(b,.65),b],
              [.075,.13,.115,.060])
        sweep('Tapered ridged tibia',[b,b.lerp(c,.17),b.lerp(c,.46),b.lerp(c,.82),c],
              [.06,.10,.086,.045,.033],12,.12)
        for j in range(3):
            t=.25+j*.22; q=b.lerp(c,t)
            outer=Vector((s*.075,0,.015))
            sweep('Small tibial spine',[q+outer*.6,q+outer,q+outer*1.50+Vector((0,0,.025))],
                  [.021,.015,.001],8)
        # Five independent articulated tarsomeres end inside the previous foot footprint.
        for j in range(5):
            start=c+Vector((0,-.025-j*.029,-.035-j*.007))
            end=start+Vector((0,-.029,-.007))
            radius=.033-j*.0035
            sweep('Tarsomere %d'%j,[start,start.lerp(end,.25),start.lerp(end,.75),end],
                  [radius*.72,radius,radius*.90,radius*.65],10)
        tip=c+Vector((0,-.17,-.064))
        for fork in (-1,1):
            sweep('Sharp paired claw',[tip,tip+Vector((fork*.025,-.02,.005)),
                tip+Vector((fork*.034,-.038,-.009)),tip+Vector((fork*.022,-.043,-.025))],
                [.017,.014,.009,.001],10)
        for j in range(25):
            angle=rng.random()*math.tau
            center=b if j%2 else c
            radius=.065 if j%2 else .033
            outward=Vector((math.cos(angle),math.sin(angle),rng.uniform(-.2,.6))).normalized()
            hair(center+outward*radius,outward,rng.uniform(.027,.055))

# Hairs along the shell's central and transverse seams, following its exact envelope.
for s in (-1,1):
    for j in range(110):
        if j<55:
            lat=rng.uniform(-.55,1.43); theta=.03
        else:
            lat=.395+rng.uniform(-.012,.012); theta=rng.uniform(.08,1.57)
        point=Vector((s*.70*math.cos(lat)*math.sin(theta),.27+.91*math.sin(lat),
                      .65+.59*math.cos(lat)*math.cos(theta)))
        normal=Vector((s*math.cos(lat)*math.sin(theta),math.sin(lat),math.cos(lat)*math.cos(theta)))
        hair(point+normal*.006,normal+Vector((s*.20,0,.1)),rng.uniform(.022,.045))

amber=bpy.data.materials.new('Golden amber sensory setae'); amber.use_nodes=True
bs=amber.node_tree.nodes['Principled BSDF']
bs.inputs['Base Color'].default_value=(.33,.14,.035,1)
bs.inputs['Roughness'].default_value=.38
points=mesh('Sensory hair roots',hairpoints,[],amber)
for name,kind,values in [('hair_rotation','FLOAT_VECTOR',hairrot),('hair_length','FLOAT',hairlength)]:
    attribute=points.data.attributes.new(name,kind,'POINT')
    for item,value in zip(attribute.data,values):
        if kind=='FLOAT_VECTOR': item.vector=value
        else: item.value=value
group=bpy.data.node_groups.new('Short tapered sensory hairs','GeometryNodeTree')
group.interface.new_socket(name='Geometry',in_out='INPUT',socket_type='NodeSocketGeometry')
group.interface.new_socket(name='Geometry',in_out='OUTPUT',socket_type='NodeSocketGeometry')
n=group.nodes; l=group.links
inp=n.new('NodeGroupInput'); out=n.new('NodeGroupOutput')
line=n.new('GeometryNodeCurvePrimitiveLine'); line.inputs['End'].default_value=(0,0,1)
resample=n.new('GeometryNodeResampleCurve'); resample.inputs['Count'].default_value=4
l.new(line.outputs['Curve'],resample.inputs['Curve'])
parameter=n.new('GeometryNodeSplineParameter')
subtract=n.new('ShaderNodeMath'); subtract.operation='SUBTRACT'; subtract.inputs[0].default_value=1
l.new(parameter.outputs['Factor'],subtract.inputs[1])
radius=n.new('GeometryNodeSetCurveRadius')
l.new(resample.outputs['Curve'],radius.inputs['Curve']); l.new(subtract.outputs[0],radius.inputs['Radius'])
circle=n.new('GeometryNodeCurvePrimitiveCircle'); circle.inputs['Resolution'].default_value=4
circle.inputs['Radius'].default_value=.0011
tube=n.new('GeometryNodeCurveToMesh')
l.new(radius.outputs['Curve'],tube.inputs['Curve']); l.new(circle.outputs['Curve'],tube.inputs['Profile Curve'])
matnode=n.new('GeometryNodeSetMaterial'); matnode.inputs['Material'].default_value=amber
l.new(tube.outputs['Mesh'],matnode.inputs['Geometry'])
inst=n.new('GeometryNodeInstanceOnPoints')
l.new(inp.outputs['Geometry'],inst.inputs['Points']); l.new(matnode.outputs['Geometry'],inst.inputs['Instance'])
rotation=n.new('GeometryNodeInputNamedAttribute'); rotation.data_type='FLOAT_VECTOR'
rotation.inputs['Name'].default_value='hair_rotation'
length=n.new('GeometryNodeInputNamedAttribute'); length.data_type='FLOAT'; length.inputs['Name'].default_value='hair_length'
scale=n.new('ShaderNodeCombineXYZ'); scale.inputs['X'].default_value=1; scale.inputs['Y'].default_value=1
l.new(length.outputs['Attribute'],scale.inputs['Z'])
l.new(rotation.outputs['Attribute'],inst.inputs['Rotation']); l.new(scale.outputs[0],inst.inputs['Scale'])
l.new(inst.outputs['Instances'],out.inputs['Geometry'])
modifier=points.modifiers.new('Geometry Nodes — fine amber hairs','NODES'); modifier.node_group=group

# Purge only unused wood materials from this new scene.
for material in list(bpy.data.materials):
    if material.users==0: bpy.data.materials.remove(material)
assert all(snapshot(bpy.data.objects[name])==value for name,value in preserved.items())
assert all((tuple(tuple(r) for r in bpy.data.objects[name].matrix_world),bpy.data.objects[name].data.energy)==value
           for name,value in lighting.items())
assert scene.camera.matrix_world==camera_matrix
scene['scope']='Chitin model visual review; existing body, eyes and studio preserved; not game integrated'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(OUT/'JapaneseBeetle_Chitin.blend'))
scene.render.filepath=str(OUT/'hero.png')
bpy.ops.render.render(write_still=True)
target=Vector((0,-.05,1.30))
for name,offset in [('front',(0,-7,1.8)),('side',(7,0,1.7))]:
    scene.camera.location=target+Vector(offset)
    scene.camera.rotation_euler=(target-scene.camera.location).to_track_quat('-Z','Y').to_euler()
    scene.render.filepath=str(OUT/(name+'.png'))
    bpy.ops.render.render(write_still=True)
bpy.ops.wm.open_mainfile(filepath=str(OUT/'JapaneseBeetle_Chitin.blend'))
assert all(snapshot(bpy.data.objects[name])==value for name,value in preserved.items())
(OUT/'validation.json').write_text(json.dumps(dict(source=str(SOURCE),reopened=True,
    preserved_meshes=list(preserved),lighting_preserved=True,camera_preserved=True,
    sensory_hairs=len(hairpoints),hairs='Geometry Nodes tapered instances',
    roughness_range=[.18,.35],coat_weight=.4,subsurface_weight=.035,eye_roughness=.05,
    game_applied=False,rigged=False),indent=2),encoding='utf-8')
print('CHITIN_BEETLE_VALIDATED',flush=True)
