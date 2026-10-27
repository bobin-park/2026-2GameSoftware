"""Fresh native Blender reference study; no previous monkey geometry is loaded."""
import bpy
import math
import json
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Art/Blender/Monkey_Reference_Restart'
OUT.mkdir(parents=True, exist_ok=True)
(OUT / 'Renders').mkdir(exist_ok=True)
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 40
scene.cycles.use_denoising = True
scene.render.resolution_x = 1000
scene.render.resolution_y = 1000
scene.render.resolution_percentage = 100
scene.world.color = (.3, .3, .3)
scene.view_settings.view_transform = 'AgX'


def material(name, rgb, roughness=.55):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*rgb, 1)
    mat.use_nodes = True
    shader = mat.node_tree.nodes.get('Principled BSDF')
    shader.inputs['Base Color'].default_value = (*rgb, 1)
    shader.inputs['Roughness'].default_value = roughness
    shader.inputs['Specular IOR Level'].default_value = .25
    return mat


red = material('Warm scarlet', (.58, .018, .012))
skin = material('Warm peach face', (.79, .49, .28))
inner = material('Ear inner peach', (.59, .28, .15))
gold = material('Golden belly', (.83, .28, .018))
brown = material('Brows and nose', (.16, .028, .008))
black = material('Deep mouth', (.032, .009, .005))
white = material('Eye white and teeth', (.94, .91, .79), .3)
pupil = material('Dark eye', (.009, .006, .003), .22)
tongue = material('Tongue', (.62, .12, .09))
objects = []


def ell(name, center, size, mat, group='head', record=True):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=48, ring_count=32, location=center)
    ob = bpy.context.object
    ob.name = name
    ob.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    ob.data.materials.append(mat)
    for face in ob.data.polygons:
        face.use_smooth = True
    if record:
        objects.append((ob, group))
    return ob


def tube(name, points, radius, mat, group='head', radii=None, record=True):
    data = bpy.data.curves.new(name, 'CURVE')
    data.dimensions = '3D'
    data.resolution_u = 16
    data.bevel_depth = radius
    data.bevel_resolution = 5
    data.use_fill_caps = True
    sp = data.splines.new('BEZIER')
    sp.bezier_points.add(len(points) - 1)
    for i, (point, co) in enumerate(zip(sp.bezier_points, points)):
        point.co = co
        point.handle_left_type = point.handle_right_type = 'AUTO'
        point.radius = radii[i] if radii else 1
    ob = bpy.data.objects.new(name, data)
    scene.collection.objects.link(ob)
    bpy.context.view_layer.objects.active = ob
    ob.select_set(True)
    bpy.ops.object.convert(target='MESH')
    ob.select_set(False)
    ob.data.materials.append(mat)
    for face in ob.data.polygons:
        face.use_smooth = True
    if record:
        objects.append((ob, group))
    return ob


def merge_sculpt(parts):
    bpy.ops.object.select_all(action='DESELECT')
    for ob in parts:
        ob.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    ob = bpy.context.object
    ob.name = 'Single oval body with connected limbs'
    remesh = ob.modifiers.new('Unified surface', 'REMESH')
    remesh.mode = 'VOXEL'
    remesh.voxel_size = .012
    bpy.ops.object.modifier_apply(modifier=remesh.name)
    smooth = ob.modifiers.new('Soft transitions', 'SMOOTH')
    smooth.factor = 1.0
    smooth.iterations = 5
    bpy.ops.object.modifier_apply(modifier=smooth.name)
    for face in ob.data.polygons:
        face.use_smooth = True
    objects.append((ob, 'body'))
    return ob


# One uninterrupted silhouette from crown to belly, without a neck pinch.
profile = [(.001, .56), (.29, .72), (.36, 1.10), (.40, 1.45),
           (.47, 1.80), (.49, 2.03), (.40, 2.34), (.22, 2.53), (.001, 2.60)]
shell_vertices = []
shell_faces = []
for segment in range(len(profile)-1):
    a = Vector(profile[max(0, segment-1)])
    b = Vector(profile[segment])
    c = Vector(profile[segment+1])
    d = Vector(profile[min(len(profile)-1, segment+2)])
    for step in range(12):
        t = step/12
        radius, height = .5*((2*b)+(-a+c)*t+(2*a-5*b+4*c-d)*t*t+(-a+3*b-3*c+d)*t*t*t)
        for j in range(96):
            angle = math.tau*j/96
            shell_vertices.append((max(.001, radius)*math.cos(angle),
                                   .75*max(.001, radius)*math.sin(angle), height))
ring_total = (len(profile)-1)*12
for row in range(ring_total-1):
    for j in range(96):
        shell_faces.append((row*96+j, row*96+(j+1)%96,
                            (row+1)*96+(j+1)%96, (row+1)*96+j))
shell_faces.append(tuple(reversed(range(96))))
shell_faces.append(tuple((ring_total-1)*96+j for j in range(96)))
shell_mesh = bpy.data.meshes.new('Continuous head body surface')
shell_mesh.from_pydata(shell_vertices, [], shell_faces)
shell_mesh.update()
shell = bpy.data.objects.new('Unbroken head and torso', shell_mesh)
scene.collection.objects.link(shell)
shell_mesh.materials.append(red)
pieces = [shell]
for s in [-1, 1]:
    pieces.append(tube('Bent arm', [(s*.25, 0, 1.40), (s*.52, -.005, 1.22),
                                  (s*.66, -.055, 1.48)], .085, red, record=False))
    pieces.append(ell('Shoulder blend', (s*.26, 0, 1.36), (.12, .12, .15), red, record=False))
    pieces.append(ell('Small hand', (s*.66, -.055, 1.51), (.10, .085, .12), red, record=False))
    pieces.append(ell('Curled thumb', (s*.575, -.115, 1.51), (.045, .055, .072), red, record=False))
    for i in range(3):
        pieces.append(ell('Rounded finger', (s*(.61+i*.045), -.09, 1.57),
                          (.028, .045, .055), red, record=False))
    pieces.append(tube('Short leg', [(s*.17, .035, .73), (s*.22, .04, .43),
                                  (s*.27, -.015, .16)], .078, red, record=False))
    pieces.append(ell('Rounded foot', (s*.28, -.11, .12), (.125, .20, .11), red, record=False))
body = merge_sculpt(pieces)


def shell_depth(x, z):
    samples = [(shell_vertices[i*96][2], shell_vertices[i*96][0]) for i in range(ring_total)]
    radius = samples[-1][1]
    for (za, ra), (zb, rb) in zip(samples, samples[1:]):
        if za <= z <= zb:
            t = (z-za)/max(zb-za, 1e-6)
            radius = ra+(rb-ra)*t
            break
    return -.75*math.sqrt(max(.001, radius*radius-x*x))


def face_depth(x, z):
    sphere = max(.055, 1-(x/.49)**2-((z-2.00)/.70)**2)
    depth = -.355 * math.sqrt(sphere) - .017
    depth -= .19 * math.exp(-(x/.35)**4-((z-1.88)/.19)**4)
    depth -= .035 * math.exp(-((abs(x)-.26)/.10)**2-((z-1.97)/.16)**2)
    return min(depth, shell_depth(x, z)-.020)

# One continuous face patch; the forehead dips centrally and the muzzle is sculpted forward.
verts = []
faces = []
count = 192
rings = 64
for ring in range(rings + 1):
    r = max(.0001, ring / rings)
    for i in range(count):
        t = math.tau * i / count
        x = .418 * r * math.cos(t)
        z = 2.035 + .485 * r * math.sin(t)
        notch = .085 * math.exp(-(x/.095)**2) * max(0, math.sin(t))**12 * r**8
        z -= notch
        y = face_depth(x, z)
        edge_blend = max(0, min(1, (r-.78)/.22))
        edge_blend = edge_blend*edge_blend*(3-2*edge_blend)
        y = y*(1-edge_blend)+(shell_depth(x, z)-.004)*edge_blend
        verts.append((x, y, z))
        if ring:
            a = (ring-1)*count+i
            b = (ring-1)*count+(i+1)%count
            faces.append((a, b, ring*count+(i+1)%count, ring*count+i))
mesh = bpy.data.meshes.new('Continuous heart face surface')
mesh.from_pydata(verts, [], faces)
mesh.update()
face = bpy.data.objects.new('Sculpted peach face and muzzle', mesh)
scene.collection.objects.link(face)
mesh.materials.append(skin)
for poly in mesh.polygons:
    poly.use_smooth = True
solid = face.modifiers.new('Soft face thickness', 'SOLIDIFY')
solid.thickness = .008
solid.offset = -1
objects.append((face, 'head'))

for s in [-1, 1]:
    ear = ell('Sculpted concave ear', (s*.47, .005, 2.03), (.15, .082, .20), skin)
    ear.data.materials.append(inner)
    for vertex in ear.data.vertices:
        p = vertex.co
        if p.y < 0:
            radius_sq = min(1, (p.x/.15)**2 + (p.z/.20)**2)
            p.y += .065 * (1-radius_sq)**2
    for poly in ear.data.polygons:
        center = sum((ear.data.vertices[i].co for i in poly.vertices), Vector()) / len(poly.vertices)
        if center.y < 0 and (center.x/.15)**2 + (center.z/.20)**2 < .62:
            poly.material_index = 1
    ear.data.update()
    paint = ear.data.color_attributes.new(name='Ear warmth', type='FLOAT_COLOR', domain='POINT')
    for vertex in ear.data.vertices:
        p = vertex.co
        r2 = (p.x/.15)**2 + (p.z/.20)**2
        blend = max(0, min(1, (.86-r2)/.30)) if p.y < 0 else 0
        blend = blend*blend*(3-2*blend)
        paint.data[vertex.index].color = tuple(skin.diffuse_color[k]*(1-blend)+inner.diffuse_color[k]*blend for k in range(4))
    ear_mat = skin.copy()
    ear_mat.name = 'Soft ear bowl shading'
    attr = ear_mat.node_tree.nodes.new('ShaderNodeVertexColor')
    attr.layer_name = 'Ear warmth'
    ear_mat.node_tree.links.new(attr.outputs['Color'], ear_mat.node_tree.nodes.get('Principled BSDF').inputs['Base Color'])
    ear.data.materials.clear()
    ear.data.materials.append(ear_mat)
    for poly in ear.data.polygons:
        poly.material_index = 0
    ell('Eye white', (s*.165, -.363, 2.185), (.086, .043, .115), white)
    ell('Eye pupil', (s*.155, -.404, 2.178), (.052, .023, .076), pupil)
    ell('Eye highlight', (s*.155-.014, -.426, 2.214), (.017, .008, .022), white)
    tube('Soft brow', [(s*.09, -.321, 2.385), (s*.17, -.319, 2.425),
                       (s*.25, -.286, 2.375)], .017, brown, radii=[.5, 1, .45])
ell('Button nose', (0, face_depth(0, 1.995)-.025, 1.995), (.052, .027, .032), brown)
mouth_vertices = []
mouth_faces = []
for i in range(65):
    u = -1 + i / 32
    x = .19 * u
    top = 1.825 + .055 * u*u
    bottom = top - .09 * (1-u*u)
    for z in [top, bottom]:
        surface = face_depth(x, z)
        mouth_vertices.append((x, surface-.026, z))
    if i:
        mouth_faces.append((2*i-2, 2*i, 2*i+1, 2*i-1))
mouth_mesh = bpy.data.meshes.new('Upturned smile surface')
mouth_mesh.from_pydata(mouth_vertices, [], mouth_faces)
mouth_mesh.update()
mouth_ob = bpy.data.objects.new('Open smile with raised corners', mouth_mesh)
scene.collection.objects.link(mouth_ob)
mouth_mesh.materials.append(black)
for poly in mouth_mesh.polygons:
    poly.use_smooth = True
objects.append((mouth_ob, 'head'))
ell('Small upper tooth band', (0, face_depth(0, 1.820)-.034, 1.820), (.105, .012, .015), white)
ell('Soft tongue', (0, face_depth(0, 1.754)-.034, 1.754), (.065, .010, .014), tongue)

# Fitted oval belly patch, not a separate floating plate.
belly_vertices = []
belly_faces = []
for row in range(33):
    r = max(.0001, row/32)
    for j in range(96):
        angle = math.tau*j/96
        x = .245*r*math.cos(angle)
        z = 1.06+.345*r*math.sin(angle)
        belly_vertices.append((x, shell_depth(x, z)-.004, z))
        if row:
            belly_faces.append(((row-1)*96+j, (row-1)*96+(j+1)%96,
                                row*96+(j+1)%96, row*96+j))
belly_mesh = bpy.data.meshes.new('Fitted oval belly surface')
belly_mesh.from_pydata(belly_vertices, [], belly_faces)
belly_mesh.update()
belly_ob = bpy.data.objects.new('Golden belly inset', belly_mesh)
scene.collection.objects.link(belly_ob)
belly_mesh.materials.append(gold)
for poly in belly_mesh.polygons:
    poly.use_smooth = True
objects.append((belly_ob, 'body'))
tube('Short curved tail', [(0, .26, .78), (.12, .46, .70), (.30, .55, .77),
                           (.34, .51, .94)], .055, red, 'tail', [1, .92, .75, .35])
tube('Small swept crown', [(-.025, .0, 2.55), (.03, .01, 2.66),
                           (-.015, .035, 2.70)], .075, red, radii=[1, .8, .2])

# A small editable rig accompanies the shape study; final locomotion is not approved.
armature = bpy.data.armatures.new('Reference study skeleton')
rig = bpy.data.objects.new('Monkey_Restart_Rig', armature)
scene.collection.objects.link(rig)
bpy.ops.object.select_all(action='DESELECT')
rig.select_set(True)
bpy.context.view_layer.objects.active = rig
bpy.ops.object.mode_set(mode='EDIT')
segments = {}


def bone(name, a, b, parent=None):
    ob = armature.edit_bones.new(name)
    ob.head, ob.tail = a, b
    if parent:
        ob.parent = armature.edit_bones[parent]
    segments[name] = (Vector(a), Vector(b))


bone('root', (0, 0, 0), (0, 0, .3))
bone('body', (0, 0, .7), (0, 0, 1.48), 'root')
bone('head', (0, 0, 1.48), (0, 0, 2.5), 'body')
bone('tail', (0, .25, .78), (.30, .55, .77), 'body')
for s, side in [(-1, 'L'), (1, 'R')]:
    bone('arm_'+side, (s*.25, 0, 1.40), (s*.52, 0, 1.22), 'body')
    bone('forearm_'+side, (s*.52, 0, 1.22), (s*.66, -.055, 1.52), 'arm_'+side)
    bone('thigh_'+side, (s*.17, .035, .73), (s*.22, .04, .43), 'body')
    bone('shin_'+side, (s*.22, .04, .43), (s*.27, -.015, .16), 'thigh_'+side)
bpy.ops.object.mode_set(mode='OBJECT')
for ob, group in objects:
    candidates = [group]
    if ob == body:
        candidates = ['body', 'head'] + [n for n in segments if n.startswith(('arm_', 'forearm_', 'thigh_', 'shin_'))]
    groups = {name: ob.vertex_groups.new(name=name) for name in candidates}
    for vertex in ob.data.vertices:
        p = ob.matrix_world @ vertex.co
        distances = []
        for name in candidates:
            a, b = segments[name]
            delta = b-a
            t = min(1, max(0, (p-a).dot(delta)/delta.length_squared))
            distances.append(((p-a-delta*t).length, name))
        distances.sort()
        selected = distances[:3]
        weights = [math.exp(-((d-selected[0][0])/.09)**2) for d, n in selected]
        total = sum(weights)
        for (d, name), weight in zip(selected, weights):
            groups[name].add([vertex.index], weight/total, 'REPLACE')
    modifier = ob.modifiers.new('Skeleton', 'ARMATURE')
    modifier.object = rig
    ob.parent = rig
rig.hide_render = True

floor = material('Ivory studio', (.78, .75, .67), .85)
ell('Studio floor', (0, 0, -.06), (200, 200, .06), floor, record=False)
for loc, energy, size in [((3, -4, 6), 500, 4), ((-4, -2, 4), 350, 4), ((2, 4, 5), 650, 3)]:
    bpy.ops.object.light_add(type='AREA', location=loc)
    light = bpy.context.object
    light.data.energy = energy
    light.data.shape = 'DISK'
    light.data.size = size
    light.rotation_euler = (Vector((0, 0, 1.4))-light.location).to_track_quat('-Z', 'Y').to_euler()
bpy.ops.object.camera_add(location=(3, -8, 3.2))
camera = bpy.context.object
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 3.35
scene.camera = camera


def camera_view(location, target, scale):
    camera.location = location
    camera.rotation_euler = (Vector(target)-camera.location).to_track_quat('-Z', 'Y').to_euler()
    camera.data.ortho_scale = scale


camera_view((3, -8, 3.2), (0, 0, 1.40), 3.35)
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'Monkey_Reference_Restart.blend'))
for name, loc, target, scale in [
    ('01_reference_pose', (3, -8, 3.2), (0, 0, 1.4), 3.35),
    ('02_front', (0, -8, 2.6), (0, 0, 1.4), 3.35),
    ('03_side', (7, -.5, 2.7), (0, 0, 1.4), 3.35),
    ('04_face', (1.4, -7, 2.8), (0, -.05, 2.1), 1.65),
]:
    camera_view(loc, target, scale)
    scene.render.filepath = str(OUT / 'Renders' / (name+'.png'))
    bpy.ops.render.render(write_still=True)
(OUT / 'manifest.json').write_text(json.dumps({
    'fresh_geometry': True,
    'bones': len(armature.bones),
    'runtime_integrated': False,
    'scope': 'reference silhouette and face study, static pose, no final animation or texture package',
    'renders': 4,
}, indent=2), encoding='utf-8')
print('REFERENCE_RESTART_COMPLETE')
