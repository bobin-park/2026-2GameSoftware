import bpy
import sys
from math import cos, exp, sin, tau
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree

source = Path("C:/2026-2GameSoftware/2026-2GSG/BaseProject_SE/Art/Blender/VillageBear_Bare_v21/VillageBear_Bare_v21.blend")
blend_tail = "--blend-tail" in sys.argv
separate_tail = "--separate-tail" in sys.argv and not blend_tail
blend_ears = "--blend-ears" in sys.argv or separate_tail or blend_tail
blend_legs = "--blend-legs" in sys.argv or blend_ears
blend_muzzle = "--blend-muzzle" in sys.argv or blend_legs
natural_digits = "--natural-digits" in sys.argv or blend_muzzle
separate_digits = "--separate-digits" in sys.argv or natural_digits
sculpt_digits = "--sculpt-digits" in sys.argv or separate_digits
version = "VillageBear_Bare_v23" if sculpt_digits else "VillageBear_Bare_v22"
if separate_digits:
    version = "VillageBear_Bare_v24"
if natural_digits:
    version = "VillageBear_Bare_v25"
if blend_muzzle:
    version = "VillageBear_Bare_v26"
if blend_legs:
    version = "VillageBear_Bare_v27"
if blend_ears:
    version = "VillageBear_Bare_v28"
if separate_tail:
    version = "VillageBear_Bare_v29"
if blend_tail:
    version = "VillageBear_Bare_v30"
out = Path(__file__).resolve().parents[2] / "Art/Blender" / version
out.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(source))
body = bpy.data.objects["Continuous bear body"]
for obj in list(bpy.context.scene.objects):
    if obj.name.startswith("Palm pad."):
        bpy.data.objects.remove(obj, do_unlink=True)

def oval_mask(x, y, cx, cy, width, height):
    radius = (((x-cx)/width)**2 + ((y-cy)/height)**2)**.5
    t = max(0, min(1, (1-radius)/.24))
    return t*t*(3-2*t)

if blend_legs:
    transition = body.vertex_groups.new(name="Hip and ankle transitions")
    for vertex in body.data.vertices:
        point = body.matrix_world @ vertex.co
        hip = exp(-((point.z - .70) / .165)**2)
        ankle = exp(-((point.z - .32) / .095)**2)
        weight = max(hip, ankle)
        if point.z > .17 and weight > .04:
            transition.add([vertex.index], weight, 'REPLACE')
    bpy.context.view_layer.objects.active = body
    smooth = body.modifiers.new("Blend hips and ankles", 'SMOOTH')
    smooth.vertex_group = transition.name
    smooth.factor = .93
    smooth.iterations = 64
    bpy.ops.object.modifier_apply(modifier=smooth.name)

if sculpt_digits:
    to_world = body.matrix_world.copy()
    to_local = to_world.inverted()
    centers = [1.52 + (index - 1.5) * .048 for index in range(4)]
    if natural_digits:
        centers = [1.52 + (index - 2) * .041 for index in range(5)]
    for vertex in body.data.vertices:
        point = to_world @ vertex.co
        if abs(point.x) < 1.22 or abs(point.z - 1.52) > .125:
            continue
        reach = min(1, (abs(point.x) - 1.22) / .12)
        reach = reach * reach * (3 - 2 * reach)
        distance = min(abs(point.z - center) for center in centers)
        digit = exp(-(distance / .015)**2)
        palm_depth = exp(-((point.y + .025) / .086)**2)
        change = reach * palm_depth * (.023 * digit - .013 * (1 - digit))
        if separate_digits:
            gap = min(abs(point.z - (a+b)*.5) for a, b in zip(centers, centers[1:]))
            groove = exp(-(gap / .010)**2)
            change = reach * (.040 * digit - .054 * groove)
        if natural_digits:
            rounded = exp(-(distance / .020)**2)
            groove = exp(-(gap / .012)**2)
            edge = max(0, 1 - abs(point.z - 1.52) / .115)
            change = reach * palm_depth * (.021 * rounded - .019 * groove + .009 * edge)
        point.x += change if point.x > 0 else -change
        vertex.co = to_local @ point
    body.data.update()

if separate_digits:
    bpy.context.view_layer.update()
    surface = BVHTree.FromObject(body, bpy.context.evaluated_depsgraph_get())
    to_world = body.matrix_world.copy()
    to_local = to_world.inverted()

mask = body.data.color_attributes.new(name="Paw pad coverage", type='FLOAT_COLOR', domain='POINT')
for vert, pixel in zip(body.data.vertices, mask.data):
    x, y, z = body.matrix_world @ vert.co
    ax = abs(x)
    front = max(0, min(1, (-y-.072)/.054))
    palm = oval_mask(ax, z, 1.163, 1.523, .120, .088)
    for index in range(5 if natural_digits else 4):
        offset = index - (2 if natural_digits else 1.5)
        reach = 1.344 - .022*abs(offset)
        spacing = .041 if natural_digits else .048
        palm = max(palm, oval_mask(ax, z, reach-.003, 1.52+offset*spacing, .044, .019))
    sole = oval_mask(ax, y, .30, -.113, .174, .203)
    for index in range(4):
        offset = index - 1.5
        sole = max(sole, oval_mask(ax, y, .30+offset*.094, -.382+.025*abs(offset), .042, .052))
    sole *= max(0, min(1, (.070-z)/.040))
    weight = max(front*palm, sole)
    pixel.color = (weight, weight, weight, 1)

mat = body.data.materials[0]
nodes, links = mat.node_tree.nodes, mat.node_tree.links
shader = nodes.get("Principled BSDF")
attribute = nodes.new('ShaderNodeVertexColor')
attribute.layer_name = mask.name
coverage = attribute.outputs['Color']
leather = nodes.new('ShaderNodeTexNoise')
leather.inputs['Scale'].default_value = 115
leather.inputs['Detail'].default_value = 2
ramp = nodes.new('ShaderNodeValToRGB')
ramp.color_ramp.elements[0].color = (.027, .018, .015, 1)
ramp.color_ramp.elements[1].color = (.096, .065, .052, 1)
links.new(leather.outputs['Fac'], ramp.inputs[0])
base = nodes.new('ShaderNodeMixRGB')
links.new(coverage, base.inputs[0])
links.new(shader.inputs['Base Color'].links[0].from_socket, base.inputs[1])
links.new(ramp.outputs['Color'], base.inputs[2])
links.new(base.outputs[0], shader.inputs['Base Color'])
bump = next(node for node in nodes if node.type == 'BUMP')
height = nodes.new('ShaderNodeMixRGB')
links.new(coverage, height.inputs[0])
links.new(bump.inputs['Height'].links[0].from_socket, height.inputs[1])
links.new(leather.outputs['Fac'], height.inputs[2])
links.new(height.outputs[0], bump.inputs['Height'])

def shape_claw(obj, direction, width, length):
    root = obj.location.copy() - direction * .024
    lateral = Vector((0, 0, 1)).cross(direction).normalized()
    up = direction.cross(lateral)
    vertices = []
    segments = 16
    for t, radius in ((0, .83), (.18, 1), (.42, .84), (.68, .58), (.88, .31), (1, .05)):
        center = root + direction * (length*t) - up * (.022*t*t)
        for i in range(segments):
            angle = tau*i/segments
            p = center + radius*width*(cos(angle)*lateral + .74*sin(angle)*up)
            vertices.append(p-root)
    faces = [tuple(reversed(range(segments)))]
    for row in range(5):
        for i in range(segments):
            a, b = row*segments+i, row*segments+(i+1)%segments
            faces.append((a,b,b+segments,a+segments))
    faces.append(tuple(range(5*segments,6*segments)))
    claw_mat = obj.data.materials[0]
    mesh = bpy.data.meshes.new("Curved horn claw")
    mesh.from_pydata(vertices, [], faces)
    mesh.materials.append(claw_mat)
    for face in mesh.polygons:
        face.use_smooth = True
    obj.data = mesh
    obj.location, obj.rotation_euler, obj.scale = root, (0,0,0), (1,1,1)
    claw_mat.node_tree.nodes.get("Principled BSDF").inputs['Base Color'].default_value = (.090,.052,.031,1)

if natural_digits:
    for side in (-1, 1):
        claws = sorted((obj for obj in bpy.context.scene.objects
                        if obj.name.startswith("Fore claw") and side * obj.location.x > 0),
                       key=lambda obj: obj.location.z)
        extra = claws[-1].copy()
        extra.name = "Fore claw fifth"
        bpy.context.collection.objects.link(extra)
        for nail, center in zip(claws + [extra], centers):
            nail.location.z = center

for obj in bpy.context.scene.objects:
    if obj.name.startswith("Fore claw"):
        side = 1 if obj.location.x > 0 else -1
        if separate_digits:
            direction = Vector((-side, 0, 0))
            center_z = min(centers, key=lambda z: abs(z - obj.location.z))
            start = to_local @ Vector((side * 1.67, -.026, center_z))
            hit, _, _, _ = surface.ray_cast(start, (to_local.to_3x3() @ direction).normalized(), .45)
            if hit is None:
                raise RuntimeError(f"No finger surface found for {obj.name}")
            obj.location = to_world @ hit + Vector((side * (.003 if natural_digits else .008), 0, 0))
        elif sculpt_digits:
            obj.location.x += side * .012
        width = .016 if natural_digits else (.019 if sculpt_digits else .022)
        length = .074 - .009 * abs(obj.location.z - 1.52) / .082 if natural_digits else (
            .081 if sculpt_digits else .086)
        shape_claw(obj, Vector((side,-.16,0)).normalized(), width, length)
    elif obj.name.startswith("Hind claw"):
        shape_claw(obj, Vector((0,-1,0)), .022, .071)

if blend_muzzle:
    muzzle = bpy.data.objects["Soft muzzle"]
    nose = bpy.data.objects["Rounded triangular nose"]
    coat = body.data.color_attributes["Fur tint"]
    hue = muzzle.data.materials[0].diffuse_color[:3]
    for vertex, color in zip(body.data.vertices, coat.data):
        point = to_world @ vertex.co
        x, y, z = point
        if y >= -.20 or abs(z - 2.015) > .31 or abs(x) > .43:
            continue
        radius = (x/.279)**2 + ((z-2.015)/.183)**2
        front = max(0, min(1, (-y-.20)/.15))
        depth = .132 * exp(-1.26 * radius) * front
        point.y -= depth
        vertex.co = to_local @ point
        fade = .91 * exp(-1.45 * radius) * front
        color.color = (*[a + (b-a)*fade for a,b in zip(color.color[:3], hue)], 1)
    body.data.update()
    bpy.context.view_layer.update()
    face_surface = BVHTree.FromObject(body, bpy.context.evaluated_depsgraph_get())
    inward = (to_local.to_3x3() @ Vector((0, 1, 0))).normalized()

    def face_depth(x, z):
        hit, _, _, _ = face_surface.ray_cast(to_local @ Vector((x, -.9, z)), inward, .8)
        if hit is None:
            raise RuntimeError("No face surface found beneath facial feature")
        return (to_world @ hit).y

    nose.location.y = face_depth(0, nose.location.z) + .010
    for obj in bpy.context.scene.objects:
        if obj.type != 'MESH' or not obj.name.startswith(("Tapered smile", "Nose to mouth")):
            continue
        transform = obj.matrix_world.copy()
        inverse_transform = transform.inverted()
        for vertex in obj.data.vertices:
            point = transform @ vertex.co
            height = (point.z - 2.005) / .174
            horizontal = point.x / (.305 * (1 + .15 * height))
            old_depth = -.414 - .184 * max(0, 1-horizontal**2-height**2)**.5
            point.y += face_depth(point.x, point.z) - old_depth + .002
            vertex.co = inverse_transform @ point
    bpy.data.objects.remove(muzzle, do_unlink=True)

if blend_ears:
    for vertex in body.data.vertices:
        point = to_world @ vertex.co
        distance = ((abs(point.x) - .416) / .115)**2 + ((point.z - 2.475) / .095)**2
        depth = exp(-((point.y + .042) / .155)**2)
        point.x += (.030 if point.x > 0 else -.030) * exp(-distance) * depth
        vertex.co = to_local @ point
    body.data.update()

    for ear in (obj for obj in bpy.context.scene.objects if obj.name.startswith("Sculpted ear ")):
        side = 1 if ear.location.x > 0 else -1
        ear.location.x -= side * .013
        ear.location.y += .018
        ear.location.z -= .013
        ear.rotation_euler.z = side * .10
        tint = ear.data.color_attributes.new(name="Ear coat gradient", type='FLOAT_COLOR', domain='POINT')
        for vertex, pixel in zip(ear.data.vertices, tint.data):
            x, y, z = vertex.co
            radius = ((x / .202)**2 + (z / .216)**2)**.5
            cavity = max(0, min(1, (.82 - radius) / .35))
            front = max(0, min(1, (-y + .015) / .055))
            inner = cavity * front
            warm = (.253, .114, .059)
            deep = (.126, .055, .031)
            base = (.26, .10, .044)
            blend = min(1, inner * (1.2 - .26 * max(0, z / .216)))
            inner_color = tuple(a + (b-a)*cavity for a,b in zip(warm, deep))
            pixel.color = (*[a + (b-a)*blend for a,b in zip(base, inner_color)], 1)
            root = max(0, min(1, (-z - .035) / .145))
            vertex.co.x -= side * .044 * root * root
            vertex.co.y += .028 * root * root
        ear_mat = ear.data.materials[0].copy()
        ear_mat.name = "Ear fur with recessed bowl"
        ear_nodes, ear_links = ear_mat.node_tree.nodes, ear_mat.node_tree.links
        ear_bsdf = ear_nodes.get("Principled BSDF")
        attribute = ear_nodes.new('ShaderNodeVertexColor')
        attribute.layer_name = tint.name
        ear_links.new(attribute.outputs['Color'], ear_bsdf.inputs['Base Color'])
        ear.data.materials.clear()
        ear.data.materials.append(ear_mat)
        for polygon in ear.data.polygons:
            polygon.material_index = 0
            polygon.use_smooth = True
        smooth_ear = ear.modifiers.new("Smooth ear bowl and rim", 'SUBSURF')
        smooth_ear.levels = 2
        smooth_ear.render_levels = 2

if separate_tail:
    for vertex in body.data.vertices:
        point = to_world @ vertex.co
        if point.y < .29 or abs(point.x) > .20 or abs(point.z - .79) > .19:
            continue
        # Pull the fused bump back toward the surrounding rump surface.
        limit = .347 + .27 * (point.z - .79) - .38 * point.x**2
        band = max(0, min(1, (.19 - abs(point.z - .79)) / .050))
        side = max(0, min(1, (.20 - abs(point.x)) / .054))
        point.y -= .94 * band * side * max(0, point.y - limit)
        vertex.co = to_local @ point
    body.data.update()
    bpy.ops.mesh.primitive_uv_sphere_add(segments=48, ring_count=32, location=(0, .436, .789))
    tail = bpy.context.object
    tail.name = "Bear tail - rounded attached tuft"
    for vertex in tail.data.vertices:
        x, y, z = vertex.co
        taper = 1 + .17 * y
        vertex.co = (x * .153 * taper, y * .145, z * .131 * taper - .035 * y)
    tail.data.materials.append(bpy.data.materials["Chestnut fur"])
    for face in tail.data.polygons:
        face.use_smooth = True
    smoothing = tail.modifiers.new("Rounded tail silhouette", 'SUBSURF')
    smoothing.levels = 1
    smoothing.render_levels = 1

if blend_tail:
    transition = body.vertex_groups.new(name="Rump to tail transition")
    for vertex in body.data.vertices:
        x, y, z = body.matrix_world @ vertex.co
        if y <= .25:
            continue
        weight = exp(-((x / .18)**2 + ((z - .79) / .19)**2 + ((y - .367) / .090)**2))
        if weight > .035:
            transition.add([vertex.index], weight, 'REPLACE')
    bpy.context.view_layer.objects.active = body
    smooth_tail = body.modifiers.new("Blend tail root into rump", 'SMOOTH')
    smooth_tail.vertex_group = transition.name
    smooth_tail.factor = .92
    smooth_tail.iterations = 52
    bpy.ops.object.modifier_apply(modifier=smooth_tail.name)

scene = bpy.context.scene
camera = scene.camera
def framing(target, offset, scale):
    target = Vector(target)
    camera.location = target + Vector(offset)
    camera.rotation_euler = (target-camera.location).to_track_quat('-Z','Y').to_euler()
    camera.data.ortho_scale = scale

bpy.context.preferences.filepaths.save_version = 0
scene.render.filepath = str(out / "VillageBear_preview.png")
bpy.ops.wm.save_as_mainfile(filepath=str(out / (version + ".blend")))
bpy.ops.render.render(write_still=True)
framing((1.26,-.08,1.52), (.55,-2,.07), .61)
scene.render.filepath = str(out / "VillageBear_paw_detail.png")
bpy.ops.render.render(write_still=True)
framing((0,-.20,.15), (.28,-1.35,-1.24), 1.50)
bpy.ops.object.light_add(type='AREA', location=(0, -1.5, -1.3))
fill = bpy.context.object
fill.data.energy = 100
fill.data.size = 1.55
fill.rotation_euler = (Vector((0, -.16, .12)) - fill.location).to_track_quat('-Z', 'Y').to_euler()
scene.render.filepath = str(out / "VillageBear_sole_detail.png")
bpy.ops.render.render(write_still=True)
if blend_muzzle:
    bpy.data.objects.remove(fill, do_unlink=True)
    framing((0,-.24,2.19), (1.65,-3,.31), 1.04)
    scene.render.filepath = str(out / "VillageBear_face_detail.png")
    bpy.ops.render.render(write_still=True)
if blend_legs:
    framing((0,-.04,.53), (1.6,-3,.72), 1.34)
    scene.render.filepath = str(out / "VillageBear_leg_detail.png")
    bpy.ops.render.render(write_still=True)
if blend_ears:
    framing((0,-.04,2.35), (2.1,-3,.56), 1.36)
    scene.render.filepath = str(out / "VillageBear_ear_detail.png")
    bpy.ops.render.render(write_still=True)
if separate_tail or blend_tail:
    framing((0,.35,.80), (2.6,1.85,.30), .92)
    scene.render.filepath = str(out / "VillageBear_tail_detail.png")
    bpy.ops.render.render(write_still=True)
