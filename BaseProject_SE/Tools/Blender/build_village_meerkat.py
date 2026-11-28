import bpy
from math import cos, sin, tau
from pathlib import Path
from mathutils import Vector

out = Path(__file__).resolve().parents[2] / "Art/Blender/VillageMeerkat_v23"
out.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)

def fur(name, color, textured=True):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1)
    nodes = mat.node_tree.nodes
    links = mat.node_tree.links
    bsdf = nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (*color, 1)
    bsdf.inputs["Roughness"].default_value = .82 if textured else .34
    if textured:
        coord = nodes.new('ShaderNodeTexCoord')
        scale = nodes.new('ShaderNodeVectorMath')
        scale.operation = 'MULTIPLY'
        scale.inputs[1].default_value = (6, 6, 1.5)
        links.new(coord.outputs['Object'], scale.inputs[0])
        grain = nodes.new('ShaderNodeTexNoise')
        grain.inputs['Scale'].default_value = 32
        links.new(scale.outputs['Vector'], grain.inputs['Vector'])
        bump = nodes.new('ShaderNodeBump')
        bump.inputs['Strength'].default_value = .23
        bump.inputs['Distance'].default_value = .008
        links.new(grain.outputs['Fac'], bump.inputs['Height'])
        links.new(bump.outputs['Normal'], bsdf.inputs['Normal'])
    return mat

sand = fur("Golden sand coat", (.48, .28, .125))
cream = fur("Oat muzzle and chest", (.72, .52, .29))
mask = fur("Dark eye markings", (.13, .071, .039))
ink = fur("Nose and eyes", (.026, .015, .01), False)

def oval(name, p, radii, mat, tilt=0):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=32, ring_count=20, location=p)
    obj = bpy.context.object
    obj.name = name
    obj.scale = radii
    obj.rotation_euler.y = tilt
    obj.data.materials.append(mat)
    for face in obj.data.polygons:
        face.use_smooth = True
    return obj

def limb_sections(name, sections, center, radial_axes, material):
    count = 40
    vertices = []
    for position, width, depth in sections:
        midpoint = Vector(center(position))
        axis_a, axis_b = radial_axes
        for index in range(count):
            angle = tau * index / count
            vertices.append(midpoint + axis_a * (width * cos(angle)) + axis_b * (depth * sin(angle)))
    faces = [tuple(reversed(range(count)))]
    for row in range(len(sections) - 1):
        for index in range(count):
            a = row * count + index
            b = row * count + (index + 1) % count
            faces.append((a, b, b + count, a + count))
    last = (len(sections) - 1) * count
    faces.append(tuple(range(last, last + count)))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    mesh.materials.append(material)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)


body = oval("Torso", (0, 0, 1.18), (.38, .285, .70), sand)
neck = oval("Neck transition", (0, -.024, 1.775), (.260, .246, .408), sand)
neck.rotation_euler.x = .125
oval("Upper chest transition", (0, -.018, 1.56), (.311, .262, .332), sand)
oval("Head", (0, -.048, 2.08), (.363, .30, .353), sand)
oval("Muzzle bridge", (0, -.268, 2.027), (.206, .163, .151), sand)
oval("Muzzle tip", (0, -.335, 1.991), (.146, .139, .110), sand)
for side in (-1, 1):
    arm = ((.23, .042, .041), (.31, .109, .112), (.42, .113, .115),
           (.56, .112, .113), (.69, .109, .109), (.80, .104, .100),
           (.90, .100, .080), (1.00, .073, .054))
    limb_sections("Continuous arm", arm, lambda x: (side * x, .01, 1.56),
                  (Vector((0, side, 0)), Vector((0, 0, 1))), sand)
    oval("Palm", (side * .917, .003, 1.56), (.112, .105, .063), sand)
    leg = ((.12, .116, .127), (.22, .139, .149), (.35, .143, .154),
           (.50, .146, .157), (.65, .149, .164), (.79, .148, .170),
           (.92, .139, .151), (1.00, .073, .087))
    limb_sections("Continuous leg", leg, lambda z: (side * (.204 - .046 * z), .018, z),
                  (Vector((1, 0, 0)), Vector((0, 1, 0))), sand)
    oval("Hind foot", (side * .195, -.089, .125), (.145, .212, .119), sand)
    for digit in range(4):
        offset = digit - 1.5
        reach = 1.021 - .017 * abs(offset)
        oval("Finger", (side * reach, .003 + offset * .049, 1.555), (.082, .030, .039), sand)
        oval("Toe", (side * .195 + offset * .060, -.277 + .018 * abs(offset), .096),
             (.040, .080, .061), sand)
    oval("Thumb", (side * .937, -.093, 1.531), (.078, .043, .038), sand, side * .24)

for side in (-1, 1):
    oval("Ear root", (side * .296, .085, 2.122), (.070, .060, .073), sand, side * .13)

# A tapered tail sweeps to one side so the quarter-view silhouette stays readable.
curve = bpy.data.curves.new("Tapered tail", 'CURVE')
curve.dimensions = '3D'
curve.bevel_depth = .123
curve.bevel_resolution = 5
curve.use_fill_caps = True
spline = curve.splines.new('BEZIER')
spline.bezier_points.add(4)
for point, (position, radius) in zip(spline.bezier_points, (
    ((0, .115, .85), 1.05), ((.10, .43, .57), .84), ((.34, .72, .25), .64),
    ((.62, .93, .18), .40), ((.86, 1.03, .205), .06)
)):
    point.co = position
    point.radius = radius
    point.handle_left_type = point.handle_right_type = 'AUTO'
tail = bpy.data.objects.new("Balance tail", curve)
bpy.context.collection.objects.link(tail)
curve.materials.append(sand)
bpy.ops.object.select_all(action='DESELECT')
tail.select_set(True)
bpy.context.view_layer.objects.active = tail
bpy.ops.object.convert(target='MESH')

bpy.context.view_layer.objects.active = body
for obj in bpy.context.scene.objects:
    obj.select_set(True)
bpy.ops.object.join()
bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
body.data.remesh_voxel_size = .012
bpy.ops.object.voxel_remesh()
smooth = body.modifiers.new("Smooth body connections", 'SMOOTH')
smooth.factor = .92
smooth.iterations = 12
bpy.ops.object.modifier_apply(modifier=smooth.name)
transition = body.vertex_groups.new(name="Head to chest transition")
for vertex in body.data.vertices:
    height = vertex.co.z + body.location.z
    weight = max(0, min(1, (height - 1.43) / .22, (2.025 - height) / .16))
    weight *= max(0, min(1, (.38 - abs(vertex.co.x)) / .11))
    if weight > 0:
        transition.add([vertex.index], weight, 'REPLACE')
blend = body.modifiers.new("Smooth jaw, neck and chest", 'SMOOTH')
blend.vertex_group = transition.name
blend.factor = .9
blend.iterations = 35
bpy.ops.object.modifier_apply(modifier=blend.name)
hips = body.vertex_groups.new(name="Hip to thigh transition")
for vertex in body.data.vertices:
    height = vertex.co.z + body.location.z
    weight = max(0, min(1, (height - .43) / .27, (1.08 - height) / .21))
    if weight > 0:
        hips.add([vertex.index], weight, 'REPLACE')
blend_hips = body.modifiers.new("Smooth hips into thighs", 'SMOOTH')
blend_hips.vertex_group = hips.name
blend_hips.factor = .95
blend_hips.iterations = 48
bpy.ops.object.modifier_apply(modifier=blend_hips.name)
body.name = "Meerkat body"
for face in body.data.polygons:
    face.use_smooth = True

# Chest coloration follows the body surface.
colors = body.data.color_attributes.new(name="Coat color", type='FLOAT_COLOR', domain='POINT')
regions = body.data.color_attributes.new(name="Fur regions", type='FLOAT_COLOR', domain='POINT')
bpy.context.view_layer.update()
for vertex, color in zip(body.data.vertices, colors.data):
    x, y, z = body.matrix_world @ vertex.co
    radius = ((x / .26)**2 + ((z - 1.43) / .63)**2)**.5
    weight = max(0, min(1, (1 - radius) * 5)) * max(0, min(1, (-y - .12) * 12))
    muzzle_radius = ((x / .208)**2 + ((z - 1.989) / .125)**2)**.5
    muzzle_weight = max(0, min(1, (1 - muzzle_radius) * 3)) * max(0, min(1, (-y - .275) * 11))
    weight = max(weight, muzzle_weight)
    flank_edge = -.072 + .023 * sin(23 * z) + .012 * sin(62 * z + 15 * x)
    wrap = max(0, min(1, (y - flank_edge) / .17))
    wrap = wrap * wrap * (3 - 2 * wrap)
    trunk = max(0, min(1, (z - .72) * 12, (1.66 - z) * 10))
    torso_only = max(0, min(1, (.455 - abs(x)) / .062))
    shoulder_height = max(0, min(1, (z - 1.31) / .23))
    arm_fade = max(0, min(1, (.43 - abs(x)) / .17))
    arm_fade = arm_fade * arm_fade * (3 - 2 * arm_fade)
    tail_height = max(0, min(1, (.98 - z) / .23))
    tail_fade = max(0, min(1, (.42 - y) / .23))
    tail_fade = tail_fade * tail_fade * (3 - 2 * tail_fade)
    torso_only *= (1 - shoulder_height * (1 - arm_fade)) * (1 - tail_height * (1 - tail_fade))
    fur_edge = .24 * sin(153 * x + 37 * y + 14 * z) + .15 * sin(91 * x - 107 * y + 9 * z)
    phase = 40 * z - 8 * x * x + .62 * sin(19 * x + 11 * z) + .45 * sin(13 * z)
    stripe = (.5 + .5 * cos(phase + fur_edge))**1.7
    mottling = .77 + .14 * sin(38 * x + 17 * z) + .09 * sin(83 * x - 49 * y + 21 * z)
    dorsal = wrap * trunk * torso_only * (.09 + .68 * stripe * mottling) * (1 - weight)
    tint = tuple(a + (b - a) * weight for a, b in zip(sand.diffuse_color[:3], cream.diffuse_color[:3]))
    tint = tuple(a + (b - a) * dorsal for a, b in zip(tint, (.115, .055, .025)))
    tail_tip = max(0, min(1, (y - .71) / .32))
    tint = tuple(a + (b - a) * tail_tip for a, b in zip(tint, (.084, .044, .023)))
    pad_weight = 0
    if (abs(x) > .84 and 1.46 < z < 1.54) or (z < .065 and y < .04):
        def pad_mask(cx, cy, rx, ry):
            radius = (((abs(x) - cx) / rx)**2 + ((y - cy) / ry)**2)**.5
            t = max(0, min(1, (1 - radius) / .28))
            return t * t * (3 - 2 * t)

        if z > 1:
            pad_weight = pad_mask(.923, .004, .072, .082)
            for offset in (-1.5, -.5, .5, 1.5):
                reach = 1.021 - .017 * abs(offset)
                pad_weight = max(pad_weight, pad_mask(reach + .027, .003 + offset * .049, .036, .025))
            pad_weight *= max(0, min(1, (1.547 - z) / .022))
        else:
            pad_weight = pad_mask(.195, -.135, .105, .127)
            for offset in (-1.5, -.5, .5, 1.5):
                pad_weight = max(pad_weight, pad_mask(.195 + offset * .060,
                                                      -.304 + .018 * abs(offset), .033, .047))
            pad_weight *= max(0, min(1, (.067 - z) / .026))
    tint = tuple(a + (b - a) * pad_weight for a, b in zip(tint, (.30, .151, .100)))
    eye_x = abs(x) - .142
    eye_z = z - 2.159
    eye_radius = (((eye_x + .19 * eye_z) / .123)**2 + (eye_z / .108)**2)**.5
    eye_weight = max(0, min(1, (1 - eye_radius) / .28))
    eye_weight *= max(0, min(1, (-y - .16) / .09))
    eye_weight = eye_weight * eye_weight * (3 - 2 * eye_weight)
    tint = tuple(a + (b - a) * eye_weight for a, b in zip(tint, mask.diffuse_color[:3]))
    mouth_distance = ((x / .163)**2 + ((z - 1.972) / .097)**2)**.5
    mouth_weight = max(0, min(1, (1 - mouth_distance) / .47))
    mouth_weight *= max(0, min(1, (-y - .335) / .107))
    tint = tuple(a + (b - a) * mouth_weight for a, b in zip(tint, (.075, .057, .044)))
    ear_radius = (((abs(x) - .342) / .049)**2 + ((y - .071) / .073)**2 +
                  ((z - 2.137) / .090)**2)**.5
    ear_weight = max(0, min(1, (1 - ear_radius) / .47))
    color.color = (*[a + (b - a) * ear_weight for a, b in zip(tint, (.049, .037, .028))], 1)
    face_grain = max(0, min(1, (z - 1.81) / .31)) * max(0, min(1, (-y - .05) / .22))
    face_grain = face_grain * face_grain * (3 - 2 * face_grain)
    tail_grain = max(0, min(1, (y - .29) / .25)) * max(0, min(1, (.83 - z) / .25))
    regions.data[vertex.index].color = (face_grain, tail_grain, pad_weight, 1)
nodes = sand.node_tree.nodes
attribute = nodes.new('ShaderNodeVertexColor')
attribute.layer_name = "Coat color"
sand.node_tree.links.new(attribute.outputs['Color'], nodes.get("Principled BSDF").inputs['Base Color'])

ear_fur = fur("Charcoal outer ears", (.049, .037, .028))
ear_inner = fur("Dark inner ears", (.021, .015, .012))
nail = fur("Warm keratin claws", (.20, .113, .06), False)
for side in (-1, 1):
    for digit in range(4):
        offset = digit - 1.5
        reach = 1.021 - .017 * abs(offset)
        finger_y = .003 + offset * .049
        toe_x = side * .195 + offset * .060
        toe_y = -.277 + .018 * abs(offset)
        oval("Finger claw", (side * (reach + .073), finger_y, 1.56), (.035, .016, .015), nail, side * .18)
        oval("Toe claw", (toe_x, toe_y - .073, .106), (.019, .039, .017), nail)
nose = oval("Nose leather", (0, -.466, 2.011), (.080, .048, .044), ink)
for vertex in nose.data.vertices:
    vertex.co.x *= 1 + .41 * vertex.co.z
bpy.context.view_layer.objects.active = nose
subdiv = nose.modifiers.new("Smooth nose profile", 'SUBSURF')
subdiv.levels = 2
bpy.ops.object.modifier_apply(modifier=subdiv.name)
for side in (-1, 1):
    cutter = oval("Nostril cutter", (side * .041, -.501, 2.005), (.021, .018, .012), ink, side * .27)
    bpy.context.view_layer.objects.active = nose
    recess = nose.modifiers.new("Nostril recess", 'BOOLEAN')
    recess.operation = 'DIFFERENCE'
    recess.object = cutter
    bpy.ops.object.modifier_apply(modifier=recess.name)
    bpy.data.objects.remove(cutter, do_unlink=True)

mouth_tint = fur("Dark mouth crease", (.022, .013, .009), False)
mouth_tint.node_tree.nodes.get("Principled BSDF").inputs["Roughness"].default_value = .78
bpy.context.view_layer.update()
mouth_curve = bpy.data.curves.new("Muzzle-hugging mouth crease", 'CURVE')
mouth_curve.dimensions = '3D'
mouth_curve.bevel_depth = .006
mouth_curve.bevel_resolution = 4
mouth_curve.materials.append(mouth_tint)
mouth = bpy.data.objects.new("Mouth crease", mouth_curve)
bpy.context.collection.objects.link(mouth)
body_inverse = body.matrix_world.inverted()

def mouth_stroke(points):
    spline = mouth_curve.splines.new('POLY')
    spline.points.add(len(points) - 1)
    for point, (x, z, width) in zip(spline.points, points):
        hit, surface, _, _ = body.ray_cast(body_inverse @ Vector((x, -.8, z)), Vector((0, 1, 0)))
        if not hit:
            raise RuntimeError("Mouth crease missed the muzzle")
        position = body.matrix_world @ surface
        point.co = (position.x, position.y + .002, position.z, 1)
        point.radius = width

mouth_stroke([(0, 1.945 + .034 * i / 12, .75) for i in range(13)])
for side in (-1, 1):
    mouth_stroke([(side * .103 * t, 1.945 - .015 * sin(t * tau / 2) + .006 * t,
                   1 - .90 * t**2) for t in (i / 24 for i in range(25))])
def detailed_ear(side):
    segments = 48
    profile = ((.15, -.008), (.35, -.012), (.52, -.027), (.64, -.048),
               (.76, -.071), (.85, -.076), (.94, -.062), (1, -.035),
               (.99, .003), (.88, .038), (.64, .061), (.31, .073))
    vertices = [(0, -.007, 0)]
    for radius, depth in profile:
        for i in range(segments):
            angle = tau * i / segments
            z = .103 * radius * sin(angle)
            x = .083 * radius * cos(angle) * (1 + .14 * sin(angle))
            vertices.append((x + side * z * .22, depth + side * x * .30, z))
    back = len(vertices)
    vertices.append((0, .075, 0))
    faces = []
    materials = []
    for i in range(segments):
        j = (i + 1) % segments
        faces.append((0, i + 1, j + 1))
        materials.append(1)
        for ring in range(len(profile) - 1):
            root = 1 + ring * segments
            faces.append((root + i, root + segments + i, root + segments + j, root + j))
            materials.append(int(ring < 3))
        root = 1 + (len(profile) - 1) * segments
        faces.append((root + i, back, root + j))
        materials.append(0)
    mesh = bpy.data.meshes.new("Sculpted ear surface")
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    ear = bpy.data.objects.new("Detailed ear L" if side < 0 else "Detailed ear R", mesh)
    bpy.context.collection.objects.link(ear)
    ear.location = (side * .356, .064, 2.143)
    ear.rotation_euler.z = side * .85
    mesh.materials.append(ear_fur)
    mesh.materials.append(ear_inner)
    for face, index in zip(mesh.polygons, materials):
        face.material_index = index
        face.use_smooth = True
    subdiv = ear.modifiers.new("High-poly ear surface", 'SUBSURF')
    subdiv.levels = 2
    subdiv.render_levels = 2

for side in (-1, 1):
    detailed_ear(side)
    oval("Eye", (side * .142, -.316, 2.161), (.066, .048, .062), ink, -side * .10)

for mat in (sand, ear_fur, ear_inner):
    nodes = mat.node_tree.nodes
    links = mat.node_tree.links
    shader = nodes.get("Principled BSDF")
    base = shader.inputs["Base Color"]
    grain = next(node for node in nodes if node.type == 'TEX_NOISE')
    modulation = nodes.new('ShaderNodeMapRange')
    modulation.inputs['From Min'].default_value = .24
    modulation.inputs['From Max'].default_value = .76
    modulation.inputs['To Min'].default_value = .59
    modulation.inputs['To Max'].default_value = 1.14
    texture = grain.outputs['Fac']
    if mat == sand:
        region = nodes.new('ShaderNodeVertexColor')
        region.layer_name = "Fur regions"
        masks = nodes.new('ShaderNodeSeparateColor')
        links.new(region.outputs['Color'], masks.inputs[0])
        coordinates = next(node for node in nodes if node.type == 'TEX_COORD').outputs['Object']

        def regional_grain(label, scale, rotation=0):
            mapping = nodes.new('ShaderNodeMapping')
            mapping.label = label
            mapping.inputs['Scale'].default_value = scale
            mapping.inputs['Rotation'].default_value[2] = rotation
            links.new(coordinates, mapping.inputs['Vector'])
            noise = nodes.new('ShaderNodeTexNoise')
            noise.inputs['Scale'].default_value = 32
            links.new(mapping.outputs['Vector'], noise.inputs['Vector'])
            return noise.outputs['Fac']

        def blend_grain(mask, first, second):
            blend = nodes.new('ShaderNodeMixRGB')
            links.new(mask, blend.inputs[0])
            links.new(first, blend.inputs[1])
            links.new(second, blend.inputs[2])
            return blend.outputs[0]

        short_fur = regional_grain("Short facial fur", (9, 9, 7))
        tail_fur = regional_grain("Lengthwise tail fur", (1.35, 8.5, 8.5), -.72)
        texture = blend_grain(masks.outputs['Red'], texture, short_fur)
        texture = blend_grain(masks.outputs['Green'], texture, tail_fur)
        pad = nodes.new('ShaderNodeMixRGB')
        pad.inputs[2].default_value = (.62, .62, .62, 1)
        links.new(masks.outputs['Blue'], pad.inputs[0])
        links.new(texture, pad.inputs[1])
        texture = pad.outputs[0]
        bump = next(node for node in nodes if node.type == 'BUMP')
        links.new(texture, bump.inputs['Height'])
    links.new(texture, modulation.inputs['Value'])
    mix = nodes.new('ShaderNodeMixRGB')
    mix.blend_type = 'MULTIPLY'
    mix.inputs[0].default_value = 1
    if base.is_linked:
        links.new(base.links[0].from_socket, mix.inputs[1])
    else:
        mix.inputs[1].default_value = base.default_value
    links.new(modulation.outputs[0], mix.inputs[2])
    links.new(mix.outputs[0], base)

def short_leg_height(z):
    leg = max(0, min(1, (z - .16) / .61))
    return z - .15 * leg * leg * (3 - 2 * leg)

bpy.context.view_layer.update()
body_to_world = body.matrix_world.copy()
world_to_body = body_to_world.inverted()
for vertex in body.data.vertices:
    position = body_to_world @ vertex.co
    position.z = short_leg_height(position.z)
    vertex.co = world_to_body @ position
for obj in bpy.context.scene.objects:
    if obj == body:
        continue
    if obj.type == 'CURVE':
        for spline in obj.data.splines:
            for point in spline.points:
                point.co.z -= .15
    else:
        obj.location.z = short_leg_height(obj.location.z)

scene = bpy.context.scene
target = Vector((0, 0, 1.23))
bpy.ops.object.camera_add(location=(0, -7, 1.23))
camera = bpy.context.object
camera.rotation_euler = (target - camera.location).to_track_quat('-Z', 'Y').to_euler()
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 3.02
scene.camera = camera
for name, location, power, size in (
    ("Key", (1, -4, 5), 420, 4), ("Fill", (-4, -2, 3), 240, 4), ("Rim", (2, 3, 4), 420, 3)
):
    bpy.ops.object.light_add(type='AREA', location=location)
    lamp = bpy.context.object
    lamp.name = name
    lamp.rotation_euler = (target - lamp.location).to_track_quat('-Z', 'Y').to_euler()
    lamp.data.energy = power
    lamp.data.size = size
scene.render.engine = 'CYCLES'
scene.cycles.samples = 24
scene.cycles.use_denoising = True
scene.render.film_transparent = True
scene.render.resolution_x = scene.render.resolution_y = 800
scene.render.resolution_percentage = 100
bpy.ops.object.select_all(action='DESELECT')
bpy.context.preferences.filepaths.save_version = 0
scene.render.filepath = str(out / "VillageMeerkat_preview.png")
bpy.ops.wm.save_as_mainfile(filepath=str(out / "VillageMeerkat_v23.blend"))
bpy.ops.render.render(write_still=True)
camera.location = (2.35, -6.3, -2.45)
camera.rotation_euler = (Vector((0, 0, 1.12)) - camera.location).to_track_quat('-Z', 'Y').to_euler()
scene.render.filepath = str(out / "VillageMeerkat_paw_detail.png")
bpy.ops.render.render(write_still=True)
camera.location = (1.65, -5, 2.65)
camera.rotation_euler = (Vector((0, -.04, 2.04)) - camera.location).to_track_quat('-Z', 'Y').to_euler()
camera.data.ortho_scale = 1.05
scene.render.filepath = str(out / "VillageMeerkat_face_detail.png")
bpy.ops.render.render(write_still=True)
camera.location = (-4.3, 5, 2.9)
camera.rotation_euler = (target - camera.location).to_track_quat('-Z', 'Y').to_euler()
camera.data.ortho_scale = 3.12
scene.render.filepath = str(out / "VillageMeerkat_coat_back.png")
bpy.ops.render.render(write_still=True)
camera.location = (5, -.1, 2.23)
camera.rotation_euler = (Vector((0, -.058, 2.00)) - camera.location).to_track_quat('-Z', 'Y').to_euler()
camera.data.ortho_scale = 1.05
scene.render.filepath = str(out / "VillageMeerkat_profile.png")
bpy.ops.render.render(write_still=True)
