"""Amber resin drop in a wooden bowl: native Blender visual review only."""
import bpy
import bmesh
import hashlib
import json
import math
import random
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Art/Blender/ResinDrop_v02'
(OUT / 'Renders').mkdir(parents=True, exist_ok=True)
previous = ROOT / 'Art/Blender/Gatherables_v01/Woodland_Gatherables_v01.blend'
previous_hash = hashlib.sha256(previous.read_bytes()).hexdigest()
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 64
scene.cycles.use_denoising = True
scene.cycles.max_bounces = 12
scene.cycles.transmission_bounces = 8
scene.view_settings.view_transform = 'AgX'
scene.view_settings.look = 'AgX - Medium High Contrast'
scene.view_settings.exposure = -.45
scene.render.resolution_x = scene.render.resolution_y = 1100
scene.render.resolution_percentage = 100
rng = random.Random(70182)
model = bpy.data.collections.new('Resin_Drop_Bowl')
stage = bpy.data.collections.new('Presentation_NOT_EXPORT')
scene.collection.children.link(model)
scene.collection.children.link(stage)


def plain(name, color, roughness):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1)
    mat.use_nodes = True
    shader = mat.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Base Color'].default_value = (*color, 1)
    shader.inputs['Roughness'].default_value = roughness
    return mat


wood = plain('Hand carved warm walnut bowl', (.19, .077, .025), .62)
links = wood.node_tree.links
nodes = wood.node_tree.nodes
tex = nodes.new('ShaderNodeTexNoise')
tex.inputs['Scale'].default_value = 5
tex.inputs['Detail'].default_value = 3
coord = nodes.new('ShaderNodeTexCoord')
mapping = nodes.new('ShaderNodeVectorMath')
mapping.operation = 'MULTIPLY'
mapping.inputs[1].default_value = (3, 3, 28)
links.new(coord.outputs['Generated'], mapping.inputs[0])
links.new(mapping.outputs[0], tex.inputs['Vector'])
ramp = nodes.new('ShaderNodeValToRGB')
ramp.color_ramp.elements[0].color = (.075, .023, .007, 1)
ramp.color_ramp.elements[1].color = (.36, .18, .065, 1)
links.new(tex.outputs['Fac'], ramp.inputs[0])
links.new(ramp.outputs[0], nodes.get('Principled BSDF').inputs['Base Color'])
bump = nodes.new('ShaderNodeBump')
bump.inputs['Strength'].default_value = .16
bump.inputs['Distance'].default_value = .012
links.new(tex.outputs['Fac'], bump.inputs['Height'])
links.new(bump.outputs[0], nodes.get('Principled BSDF').inputs['Normal'])

ambers = []
for i, color in enumerate([(.95,.40,.018), (.95,.54,.055), (.74,.26,.009)]):
    mat = plain('Translucent golden resin ' + str(i), color, .16 + .025 * i)
    shader = mat.node_tree.nodes['Principled BSDF']
    shader.inputs['Transmission Weight'].default_value = .84
    shader.inputs['IOR'].default_value = 1.48
    shader.inputs['Coat Weight'].default_value = .3
    shader.inputs['Coat Roughness'].default_value = .15
    absorption = mat.node_tree.nodes.new('ShaderNodeVolumeAbsorption')
    absorption.inputs['Color'].default_value = (.92,.46,.045,1)
    absorption.inputs['Density'].default_value = 1.8
    mat.node_tree.links.new(absorption.outputs[0],mat.node_tree.nodes['Material Output'].inputs['Volume'])
    noise = mat.node_tree.nodes.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value = 70
    bump = mat.node_tree.nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value = .07
    bump.inputs['Distance'].default_value = .002
    mat.node_tree.links.new(noise.outputs['Fac'],bump.inputs['Height'])
    mat.node_tree.links.new(bump.outputs[0],shader.inputs['Normal'])
    ambers.append(mat)
inclusion = plain('Sparse trapped amber flecks', (.36,.12,.012), .4)
seam = plain('Fine amber fracture glint', (.72,.40,.10), .24)


def assign(obj, name, mat, col=model):
    obj.name = name
    for collection in list(obj.users_collection):
        collection.objects.unlink(obj)
    col.objects.link(obj)
    obj.data.materials.append(mat)
    return obj


def lathe(name, profile, material):
    sides = 80
    vertices = []
    for radius,z in profile:
        for i in range(sides):
            a = i * math.tau / sides
            jitter = 1 + .012*math.sin(a*5) + .006*math.sin(a*11)
            vertices.append((radius*math.cos(a)*jitter, radius*math.sin(a)*jitter, z+.003*math.sin(a*4)))
    faces = []
    for row in range(len(profile)-1):
        for i in range(sides):
            a=row*sides+i
            b=row*sides+(i+1)%sides
            faces.append((a,b,b+sides,a+sides))
    faces += [tuple(reversed(range(sides))),tuple((len(profile)-1)*sides+i for i in range(sides))]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    bm = bmesh.new()
    bm.from_mesh(mesh)
    bmesh.ops.recalc_face_normals(bm, faces=list(bm.faces))
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    model.objects.link(obj)
    mesh.materials.append(material)
    for face in mesh.polygons:
        face.use_smooth=True
    bevel=obj.modifiers.new('Soft carved rim', 'BEVEL')
    bevel.width=.006
    bevel.segments=2
    return obj


bowl=lathe('Shallow wooden collection bowl',[(.06,.035),(.24,.035),(.38,.105),(.49,.24),
           (.52,.315),(.515,.34),(.485,.35),(.465,.32),(.445,.265),(.35,.17),(.19,.125),(.06,.125)],wood)


def fracture(points):
    curve=bpy.data.curves.new('Short natural fracture', 'CURVE')
    curve.dimensions='3D'
    curve.bevel_depth=.0012
    curve.bevel_resolution=1
    spline=curve.splines.new('POLY')
    spline.points.add(len(points)-1)
    for v,p in zip(spline.points,points):
        v.co=(*p,1)
    obj=bpy.data.objects.new('Fine internal fracture',curve)
    model.objects.link(obj)
    curve.materials.append(seam)


for index,(position,scale) in enumerate([((-.19,.06,.42),(.245,.22,.30)),
                                        ((.19,.10,.39),(.22,.19,.255)),
                                        ((.04,-.19,.32),(.25,.18,.185)),
                                        ((-.26,-.19,.30),(.13,.12,.16))]):
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=3,radius=1,location=position)
    chunk=assign(bpy.context.object,'Irregular amber resin chunk '+str(index),ambers[index%3])
    for vertex in chunk.data.vertices:
        vertex.co *= 1 + .09*math.sin(vertex.co.x*6+vertex.co.y*3) + .06*math.sin(vertex.co.z*8-vertex.co.y*3) + rng.uniform(-.018,.018)
        # Flatten a few faces into blunt broken planes, avoiding needle-like crystal shapes.
        vertex.co.z=max(-.78,min(.83,vertex.co.z))
        vertex.co.x=max(-.86,min(.9,vertex.co.x))
    chunk.scale=scale
    decimate=chunk.modifiers.new('Broad irregular fracture planes','DECIMATE')
    decimate.ratio=.35
    bpy.context.view_layer.objects.active=chunk
    bpy.ops.object.modifier_apply(modifier=decimate.name)
    bevel=chunk.modifiers.new('Soft brittle edges','BEVEL')
    bevel.width=.045
    bevel.segments=3
    chunk.rotation_euler=(rng.uniform(-.25,.25),rng.uniform(-.25,.25),rng.uniform(-.4,.4))
    for j in range(5):
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=1,radius=1)
        fleck=assign(bpy.context.object,'Trapped organic fleck',inclusion)
        fleck.location=Vector(position)+Vector((rng.uniform(-.10,.10),rng.uniform(-.07,.07),rng.uniform(-.08,.08)))
        fleck.scale=(.006,.003,.009)
    for j in range(3):
        z=position[2]+rng.uniform(-.07,.08)
        fracture([(position[0]-.07,position[1]-.06,z),
                  (position[0]-.02,position[1]-.08,z+.025),
                  (position[0]+.04,position[1]-.06,z+.015)])

floor=plain('Soft warm parchment backdrop',(.34,.32,.27),.85)
bpy.ops.mesh.primitive_plane_add(size=200,location=(0,0,.005))
assign(bpy.context.object,'Review ground',floor,stage)
world=bpy.data.worlds.new('Amber review studio')
world.use_nodes=True
world.node_tree.nodes['Background'].inputs[0].default_value=(.77,.82,.9,1)
world.node_tree.nodes['Background'].inputs[1].default_value=.35
scene.world=world
for name,pos,energy,color,size in [('Soft front',(-3,-4,5),520,(1,.88,.7),4),
                                  ('Gentle fill',(3,-1,3),360,(.8,.89,1),3),
                                  ('Amber backlight',(0,3,3),650,(1,.91,.72),2.5)]:
    data=bpy.data.lights.new(name,'AREA')
    data.energy=energy
    data.color=color
    data.size=size
    obj=bpy.data.objects.new(name,data)
    stage.objects.link(obj)
    obj.location=pos
    obj.rotation_euler=(Vector((0,0,.25))-obj.location).to_track_quat('-Z','Y').to_euler()
camera_data=bpy.data.cameras.new('Resin review camera')
camera=bpy.data.objects.new('Resin review camera',camera_data)
stage.objects.link(camera)
scene.camera=camera
camera_data.type='ORTHO'
camera_data.ortho_scale=1.62


def view(pos):
    camera.location=pos
    camera.rotation_euler=(Vector((0,0,.32))-camera.location).to_track_quat('-Z','Y').to_euler()


view((1.5,-2.5,1.8))
scene['scope']='Resin drop visual approval; twig/resin intended as tree harvest drops, not standalone nodes'
scene['prior_request']='Small collection bowl retained; translucent fractured amber guided by user photos'
path=OUT/'Woodland_Resin_Drop_v02.blend'
bpy.ops.wm.save_as_mainfile(filepath=str(path))
for name,pos in [('01_resin_bowl',(1.5,-2.5,1.8)),('02_top',(0,-.01,3)),('03_side',(2,-3,.9))]:
    view(pos)
    scene.render.filepath=str(OUT/'Renders'/(name+'.png'))
    bpy.ops.render.render(write_still=True)
bpy.ops.wm.open_mainfile(filepath=str(path))
objects=bpy.data.collections['Resin_Drop_Bowl'].objects
triangles=0
for obj in objects:
    evaluated=obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh=evaluated.to_mesh()
    assert all(math.isfinite(c) for v in mesh.vertices for c in v.co)
    mesh.calc_loop_triangles()
    triangles+=len(mesh.loop_triangles)
    evaluated.to_mesh_clear()
assert hashlib.sha256(previous.read_bytes()).hexdigest()==previous_hash
report=dict(objects=len(objects),triangles=triangles,previous_source_unchanged=True,
            source_reopened=True,game_applied=False,scope=bpy.context.scene['scope'])
(OUT/'validation.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
print('RESIN_DROP_NATIVE_VALIDATION_OK',report,flush=True)
