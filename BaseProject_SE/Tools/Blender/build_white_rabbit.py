"""Build an editable stylized white rabbit and its studio previews."""
import math
import sys
from pathlib import Path

import bpy
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as props


props.start("WhiteRabbit")
out = props.ROOT / "Art/Blender/WhiteRabbit_v21"
out.mkdir(parents=True, exist_ok=True)

def fur_texture(material, stretch, bump_strength):
    nodes = material.node_tree.nodes
    links = material.node_tree.links
    shader = nodes["Principled BSDF"]
    shader.inputs["Sheen Weight"].default_value = .34
    shader.inputs["Sheen Roughness"].default_value = .56
    geometry = nodes.new("ShaderNodeNewGeometry")
    fibers = nodes.new("ShaderNodeVectorMath")
    fibers.label = "Elongate fibers along the coat"
    fibers.operation = "MULTIPLY"
    fibers.inputs[1].default_value = stretch
    links.new(geometry.outputs["Position"], fibers.inputs[0])

    guard = nodes.new("ShaderNodeTexNoise")
    guard.label = "Directional guard hair"
    guard.inputs["Scale"].default_value = 116
    guard.inputs["Detail"].default_value = 2
    links.new(fibers.outputs["Vector"], guard.inputs["Vector"])
    underfur = nodes.new("ShaderNodeTexNoise")
    underfur.label = "Fine underfur"
    underfur.inputs["Scale"].default_value = 225
    underfur.inputs["Detail"].default_value = 2
    links.new(geometry.outputs["Position"], underfur.inputs["Vector"])

    density = nodes.new("ShaderNodeMixRGB")
    density.inputs[0].default_value = .26
    links.new(guard.outputs["Fac"], density.inputs[1])
    links.new(underfur.outputs["Fac"], density.inputs[2])

    ramp = next(node for node in nodes if node.type == "VALTORGB")
    ramp.color_ramp.elements[0].position = .22
    ramp.color_ramp.elements[0].color = (.68, .636, .58, 1)
    ramp.color_ramp.elements[1].position = .78
    ramp.color_ramp.elements[1].color = (.96, .935, .884, 1)
    links.new(density.outputs[0], ramp.inputs[0])

    bump = next(node for node in nodes if node.type == "BUMP")
    bump.inputs["Strength"].default_value = bump_strength
    bump.inputs["Distance"].default_value = .0048
    links.new(density.outputs[0], bump.inputs["Height"])

    roughness = nodes.new("ShaderNodeMapRange")
    roughness.inputs["To Min"].default_value = .57
    roughness.inputs["To Max"].default_value = .79
    links.new(density.outputs[0], roughness.inputs["Value"])
    links.new(roughness.outputs[0], shader.inputs["Roughness"])
    return fibers, bump, density


white = props.material("Rabbit coat | white guard hair and underfur", (.91, .88, .82), roughness=.68)
fur_texture(white, (1.65, 1.31, .24), .31)


def solid(name, color, roughness):
    material = bpy.data.materials.new(name)
    material.diffuse_color = (*color, 1)
    material.use_nodes = True
    shader = material.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*color, 1)
    shader.inputs["Roughness"].default_value = roughness
    return material


pink = solid("Soft pink nose", (.65, .22, .28), .36)
black = solid("Glossy black eyes", (.005, .004, .005), .18)
mouth = solid("Warm grey lip line", (.21, .145, .14), .62)


def ell(name, center, radii, material=white):
    obj = props.ell(name, center, radii, material)
    modifier = obj.modifiers.new("Smooth surface", "SUBSURF")
    modifier.levels = 2
    modifier.render_levels = 2
    return obj


def join_fur(name, objects):
    bpy.ops.object.select_all(action="DESELECT")
    for obj in objects:
        obj.modifiers.clear()
        obj.select_set(True)
    bpy.context.view_layer.objects.active = objects[0]
    bpy.ops.object.join()
    obj = bpy.context.object
    obj.name = name
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    remesh = obj.modifiers.new("Join intersecting fur volumes", "REMESH")
    remesh.mode = "VOXEL"
    remesh.voxel_size = .016
    bpy.ops.object.modifier_apply(modifier=remesh.name)
    smooth = obj.modifiers.new("Soften volume junctions", "SMOOTH")
    smooth.factor = 1
    smooth.iterations = 13
    for face in obj.data.polygons:
        face.use_smooth = True
    obj.modifiers.new("Smooth fur surface", "SUBSURF").render_levels = 1
    return obj


ear_material = white.copy()
ear_material.name = "Ear | pink bowl fading into white rim"
nodes = ear_material.node_tree.nodes
links = ear_material.node_tree.links
shader = nodes["Principled BSDF"]
base = shader.inputs["Base Color"].links[0].from_socket
attribute = nodes.new("ShaderNodeAttribute")
attribute.attribute_name = "Inner Ear"
blend = nodes.new("ShaderNodeMixRGB")
fold_tint = nodes.new("ShaderNodeAttribute")
fold_tint.attribute_name = "Ear Depth"
pink_tones = nodes.new("ShaderNodeMixRGB")
pink_tones.inputs[1].default_value = (.46, .17, .21, 1)
pink_tones.inputs[2].default_value = (.86, .47, .50, 1)
links.new(fold_tint.outputs["Fac"], pink_tones.inputs[0])
links.new(pink_tones.outputs[0], blend.inputs[2])
shader.inputs["Subsurface Weight"].default_value = .05
ear_bump = next(node for node in nodes if node.type == "BUMP")
ear_softness = nodes.new("ShaderNodeMapRange")
links.new(attribute.outputs["Fac"], ear_softness.inputs["Value"])
ear_softness.inputs["To Min"].default_value = .27
ear_softness.inputs["To Max"].default_value = .085
links.new(ear_softness.outputs["Result"], ear_bump.inputs["Strength"])
links.new(attribute.outputs["Fac"], blend.inputs[0])
links.new(base, blend.inputs[1])
links.new(blend.outputs[0], shader.inputs["Base Color"])


def ear(side):
    # Elliptical rings run from the inner bowl over the lip to the back of the pinna.
    rings = [(.012, .065, 1), (.28, .052, .99), (.57, .018, .89),
             (.76, -.037, .60), (.88, -.065, .13), (.96, -.053, 0),
             (1, .006, 0), (.96, .080, 0), (.72, .135, 0), (.35, .157, 0), (.012, .165, 0)]
    steps = 64
    vertices, tint, tones, faces = [], [], [], []
    for scale, depth, color in rings:
        for step in range(steps):
            angle = math.tau * step / steps
            height = scale * math.sin(angle)
            width = scale * math.cos(angle) * (.225 + .025 * height - .046 * height ** 2)
            bend = .075 * height + .10 * max(0, height) ** 2
            fold = .038 * math.exp(-((width + .068) / .055) ** 2 - ((height + .49) / .27) ** 2)
            inner = min(1, color * 1.25)
            vertices.append((side * (.395 + .18 * height + width),
                             -.08 + depth + bend + .22 * width - fold * inner,
                             3.18 + .68 * height))
            tint.append(color * (.90 + .10 * (height + 1) / 2))
            tones.append(max(.10, min(1, .68 + .33 * height - 4.0 * fold)))
    for row in range(len(rings) - 1):
        for col in range(steps):
            a = row * steps + col
            b = row * steps + (col + 1) % steps
            face = (a, b, b + steps, a + steps)
            faces.append(face if side < 0 else tuple(reversed(face)))
    for row in (0, len(rings) - 1):
        offset = row * steps
        cap = tuple(range(offset, offset + steps))
        faces.append(cap if (row == 0) == (side > 0) else tuple(reversed(cap)))
    obj = props.mesh("Ear.L" if side > 0 else "Ear.R", vertices, faces, ear_material)
    mask = obj.data.attributes.new("Inner Ear", "FLOAT", "POINT")
    for entry, weight in zip(mask.data, tint):
        entry.value = weight
    depth_mask = obj.data.attributes.new("Ear Depth", "FLOAT", "POINT")
    for entry, weight in zip(depth_mask.data, tones):
        entry.value = weight
    modifier = obj.modifiers.new("Rounded ear rim", "SUBSURF")
    modifier.levels = modifier.render_levels = 2
    return obj


def torso():
    # Gradual profiles define the pelvis, waist and rib cage in one volume.
    sections = [
        (.77, .055, .025, .022), (.86, .085, .32, .25),
        (1.01, .060, .391, .331), (1.20, .027, .490, .385),
        (1.41, .012, .483, .376), (1.60, -.014, .423, .329),
        (1.79, -.026, .349, .269), (1.94, -.035, .294, .226),
        (2.07, -.055, .245, .205), (2.20, -.077, .193, .177),
        (2.27, -.083, .035, .030),
    ]
    count = 48
    vertices = []
    for height, center_y, width, depth in sections:
        for col in range(count):
            angle = math.tau * col / count
            vertices.append((width * math.cos(angle), center_y + depth * math.sin(angle), height))
    faces = []
    for row in range(len(sections) - 1):
        for col in range(count):
            a = row * count + col
            b = row * count + (col + 1) % count
            faces.append((a, b, b + count, a + count))
    faces.append(tuple(reversed(range(count))))
    start = (len(sections) - 1) * count
    faces.append(tuple(range(start, start + count)))
    obj = props.mesh("Torso profile", vertices, faces, white)
    modifier = obj.modifiers.new("Round torso profile", "SUBSURF")
    modifier.levels = 2
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=modifier.name)
    return obj


def arm_and_palm(side):
    # Use one cross-section profile across the elbow, wrist and palm.
    sections = ((.22, .040, .044), (.30, .107, .112), (.42, .117, .122),
                (.59, .115, .119), (.75, .113, .113), (.91, .111, .107),
                (1.03, .112, .103), (1.13, .106, .095), (1.19, .087, .067),
                (1.22, .047, .036))
    count = 48
    vertices = []
    for reach, height, depth in sections:
        for column in range(count):
            angle = math.tau * column / count
            vertices.append((side * reach, -.028 + depth * math.cos(angle),
                             1.83 + height * math.sin(angle)))
    faces = [tuple(reversed(range(count)))]
    for row in range(len(sections) - 1):
        for column in range(count):
            a = row * count + column
            b = row * count + (column + 1) % count
            faces.append((a, b, b + count, a + count))
    end = (len(sections) - 1) * count
    faces.append(tuple(range(end, end + count)))
    if side < 0:
        faces = [tuple(reversed(face)) for face in faces]
    return props.mesh("Continuous arm and palm", vertices, faces, white)


def continuous_leg(side):
    sections = ((.285, .006, .14, .115), (.282, .008, .25, .138),
                (.276, -.011, .41, .144), (.268, -.028, .58, .147),
                (.259, -.007, .75, .151), (.248, .023, .91, .155),
                (.239, .051, 1.08, .151), (.235, .058, 1.19, .07))
    count = 48
    vertices = []
    for x, y, z, radius in sections:
        for index in range(count):
            angle = math.tau * index / count
            vertices.append((side * x + radius * math.cos(angle),
                             y + radius * math.sin(angle), z))
    faces = [tuple(reversed(range(count)))]
    for row in range(len(sections) - 1):
        for index in range(count):
            a = row * count + index
            b = row * count + (index + 1) % count
            faces.append((a, b, b + count, a + count))
    end = (len(sections) - 1) * count
    faces.append(tuple(range(end, end + count)))
    return props.mesh("Continuous leg", vertices, faces, white)


head = ell("Head | tapered forehead and broad cheeks", (0, -.16, 2.48), (.58, .51, .50))
for vertex in head.data.vertices:
    height = vertex.co.z
    vertex.co.x *= 1.04 - .19 * height - .08 * height ** 2
parts = [torso(), head,
         ell("Soft lower jaw", (0, -.335, 2.23), (.40, .30, .18)),
         ell("Shared muzzle bridge", (0, -.535, 2.338), (.283, .159, .137))]
for side in (-1, 1):
    parts.append(arm_and_palm(side))
    thumb = ell("Rounded thumb", (side * 1.06, -.075, 1.742), (.074, .055, .052))
    thumb.rotation_euler.y = side * .26
    parts.append(thumb)
    for offset, reach in ((-.073, 1.157), (0, 1.191), (.071, 1.166)):
        parts.append(ell("Rounded finger", (side * reach, -.032, 1.83 + offset),
                         (.086, .059, .040)))

    parts.append(continuous_leg(side))
    parts.append(ell("Hind paw | heel", (side * .285, .009, .115), (.136, .195, .12)))
    parts.append(ell("Hind paw | instep", (side * .290, -.115, .166), (.143, .209, .122)))
    parts.append(ell("Hind paw | broad forefoot", (side * .305, -.259, .097), (.179, .200, .110)))
    for offset, reach in ((-.109, -.418), (0, -.448), (.105, -.421)):
        digit = ell("Rounded hind toe", (side * (.305 + offset), reach, .083),
                    (.068, .109, .081))
        digit.rotation_euler.z = side * .08
        parts.append(digit)

    # Flatten the ground contact across all volumes that make up the paw.
    for volume in parts[-6:]:
        for vertex in volume.data.vertices:
            floor = (.002 - volume.location.z) / volume.scale.z
            vertex.co.z = max(vertex.co.z, floor)
    cheek = ell("Full cheek", (side * .354, -.333, 2.363), (.276, .280, .216))
    cheek.rotation_euler.z = side * .25
    parts.append(cheek)
    parts.append(ell("Muzzle transition", (side * .139, -.511, 2.304), (.216, .177, .125)))
body = join_fur("Rabbit | continuous biped body", parts)
# Sculpt shallow digit valleys into the continuous fur surface.
bpy.context.view_layer.update()
matrix = body.matrix_world.copy()
inverse = matrix.inverted()
for vertex in body.data.vertices:
    point = matrix @ vertex.co
    x, y, z = abs(point.x), point.y, point.z
    if x > 1.06 and y < -.048 and 1.71 < z < 1.94:
        fingers = sum(math.exp(-((z - split) / .016) ** 2) for split in (1.794, 1.866))
        thumb_fold = math.exp(-((z - 1.765 - .34 * (x - 1.07)) / .016) ** 2
                              - ((x - 1.095) / .064) ** 2)
        point.y += .025 * fingers * math.exp(-((x - 1.183) / .090) ** 2) + .022 * thumb_fold
        vertex.co = inverse @ point
    elif y < -.34 and .061 < z < .22:
        splits = sum(math.exp(-((x - split) / .017) ** 2) for split in (.251, .358))
        crease_length = math.exp(-((y + .474) / .105) ** 2)
        upper_surface = max(0, min(1, (z - .061) / .066))
        point.z -= .034 * splits * crease_length * upper_surface
        vertex.co = inverse @ point

def fur_ridge(x, z, center_x, center_z, slope, length, width):
    across = x - center_x
    along = z - center_z - slope * across
    return math.exp(-(across / length) ** 2 - (along / width) ** 2)


# Low relief along the fur direction keeps the sculpt soft at normal viewing distance.
cheek_locks = ((.46, 2.40, .38), (.49, 2.35, .24), (.47, 2.30, .10))
chest_locks = ((.073, 1.86, -1.5), (.115, 1.81, -1.2), (.15, 1.76, -.95))
for vertex in body.data.vertices:
    point = matrix @ vertex.co
    x, y, z = abs(point.x), point.y, point.z
    if y < -.29 and x > .28 and 2.19 < z < 2.51:
        depth = sum(fur_ridge(x, z, cx, cz, slope, .079, .018)
                    for cx, cz, slope in cheek_locks)
        point.y -= .014 * depth
    elif y < -.17 and x < .27 and 1.61 < z < 1.99:
        depth = sum(fur_ridge(x, z, cx, cz, slope, .064, .024)
                    for cx, cz, slope in chest_locks)
        point.y -= .012 * depth
    else:
        continue
    vertex.co = inverse @ point

# Tint the breast and belly on the shared fur surface.
bpy.context.view_layer.update()
belly_mask = body.data.attributes.new("Belly Fur", "FLOAT", "POINT")
for vertex, entry in zip(body.data.vertices, belly_mask.data):
    x, y, z = body.matrix_world @ vertex.co
    radius = math.hypot(x / .329, (z - 1.39) / .457)
    edge = 1 + .023 * math.sin(x * 106 + z * 25) + .012 * math.sin(x * 167 - z * 38)
    t = max(0, min(1, (edge - radius) / .17)) if y < -.12 else 0
    entry.value = t * t * (3 - 2 * t)

cheek_mask = body.data.attributes.new("Cheek Blush", "FLOAT", "POINT")
for vertex, entry in zip(body.data.vertices, cheek_mask.data):
    x, y, z = body.matrix_world @ vertex.co
    radius = math.hypot((abs(x) - .405) / .169, (z - 2.347) / .097)
    t = max(0, 1 - radius) if y < -.39 else 0
    entry.value = .88 * t * t * (3 - 2 * t)

body_fur = white.copy()
body_fur.name = "White coat with soft pink belly"
nodes = body_fur.node_tree.nodes
links = body_fur.node_tree.links
shader = nodes["Principled BSDF"]
base = shader.inputs["Base Color"].links[0].from_socket
attribute = nodes.new("ShaderNodeAttribute")
attribute.attribute_name = belly_mask.name
mix = nodes.new("ShaderNodeMixRGB")
mix.inputs[2].default_value = (.91, .52, .58, 1)
links.new(attribute.outputs["Fac"], mix.inputs[0])
links.new(base, mix.inputs[1])
cheek_attribute = nodes.new("ShaderNodeAttribute")
cheek_attribute.attribute_name = cheek_mask.name
blush = nodes.new("ShaderNodeMixRGB")
blush.inputs[2].default_value = (.92, .52, .57, 1)
links.new(cheek_attribute.outputs["Fac"], blush.inputs[0])
links.new(mix.outputs[0], blush.inputs[1])
coat_variation = nodes.new("ShaderNodeMixRGB")
coat_variation.blend_type = "MULTIPLY"
coat_variation.inputs[0].default_value = .30
links.new(blush.outputs[0], coat_variation.inputs[1])
links.new(base, coat_variation.inputs[2])
links.new(coat_variation.outputs[0], shader.inputs["Base Color"])
body.data.materials.clear()
body.data.materials.append(body_fur)
for polygon in body.data.polygons:
    polygon.material_index = 0

tail = ell("Round white tail with softly sculpted fur", (0, .419, 1.10), (.197, .181, .193))
for vertex in tail.data.vertices:
    x, y, z = vertex.co
    angle = math.atan2(z, x)
    root_fade = max(0, y) ** .65
    ridges = .045 * math.sin(9 * angle + 3.6 * y) + .018 * math.sin(15 * angle - 2 * y)
    vertex.co *= 1 + root_fade * ridges
for side in (-1, 1):
    shell = ear(side)
    bpy.context.view_layer.update()
    surface = BVHTree.FromObject(shell, bpy.context.evaluated_depsgraph_get())
    for index in range(10):
        angle = index * 1.8
        x = side * (.296 + .009 * index + .012 * math.sin(angle))
        z = 2.75 + .019 * index
        root, _, _, _ = surface.ray_cast(Vector((x, -.6, z)), Vector((0, 1, 0)), 1)
        if root is None:
            continue
        tip = root + Vector((side * (.014 + .008 * math.sin(angle)), -.025, .064))
        props.tube("Ear | fine ivory hair", [root + Vector((0, .009, 0)),
                   root.lerp(tip, .54) + Vector((0, -.012, 0)), tip],
                   [.009, .006, .001], white, 8)
    eye = ell("Black eye", (side * .255, -.569, 2.58), (.125, .065, .137), black)
    eye.rotation_euler.z = side * .28

bpy.context.view_layer.update()
face_surface = BVHTree.FromObject(body, bpy.context.evaluated_depsgraph_get())
body_to_world = body.matrix_world.copy()
world_to_body = body_to_world.inverted()
face_direction = (world_to_body.to_3x3() @ Vector((0, 1, 0))).normalized()


def face_point(x, z, relief=0):
    origin = world_to_body @ Vector((x, -2, z))
    hit, _, _, _ = face_surface.ray_cast(origin, face_direction, 3)
    if hit is None:
        raise RuntimeError(f"No face surface at {x}, {z}")
    return body_to_world @ hit + Vector((0, -relief, 0))

nose = ell("Pink nose", face_point(0, 2.365, .011), (.096, .046, .060), pink)
for vertex in nose.data.vertices:
    vertex.co.x *= .72 + .28 * (vertex.co.z + 1) / 2


def lip_line(name, points, depth, profile):
    curve = bpy.data.curves.new(name, "CURVE")
    curve.dimensions = "3D"
    curve.bevel_depth = depth
    curve.bevel_resolution = 3
    spline = curve.splines.new("BEZIER")
    spline.bezier_points.add(len(points) - 1)
    for point, position, radius in zip(spline.bezier_points, points, profile):
        point.co = position
        point.handle_left_type = point.handle_right_type = "AUTO"
        point.radius = radius
    obj = bpy.data.objects.new(name, curve)
    props.model.objects.link(obj)
    curve.materials.append(mouth)


lip_line("Philtrum", [face_point(0, z, -.0012) for z in (2.337, 2.304, 2.282)],
         .0048, (.55, .82, .86))
for side in (-1, 1):
    smile = ((0, 2.282), (.037, 2.266), (.072, 2.263), (.111, 2.272), (.139, 2.280))
    lip_line("Soft lip", [face_point(side * x, z, -.0007) for x, z in smile],
             .0063, (.84, 1, .76, .35, .10))

# Shorten the legs through a smooth height remap while preserving the foot silhouette.
leg_reduction = .22
bpy.context.view_layer.update()
body_to_world = body.matrix_world.copy()
world_to_body = body_to_world.inverted()
for vertex in body.data.vertices:
    point = body_to_world @ vertex.co
    blend = max(0, min(1, (point.z - .23) / .77))
    point.z -= leg_reduction * blend * blend * (3 - 2 * blend)
    vertex.co = world_to_body @ point

for obj in props.model.objects:
    if obj != body:
        obj.location.z -= leg_reduction

# Conform each pad to the final posed mesh, including the compressed legs.
bpy.context.view_layer.update()
paw_surface = BVHTree.FromObject(body, bpy.context.evaluated_depsgraph_get())
pad_material = props.material("Pink paw pads", (.72, .30, .37), roughness=.57)
pad_bump = next(node for node in pad_material.node_tree.nodes if node.type == "BUMP")
pad_bump.inputs["Strength"].default_value = .12
pad_bump.inputs["Distance"].default_value = .002


def add_paw_pad(name, center, width, length, sole=False):
    count = 40
    direction = Vector((0, 0, 1) if sole else (0, 1, 0))
    local_direction = (world_to_body.to_3x3() @ direction).normalized()
    width_axis = Vector((1, 0, 0))
    length_axis = Vector((0, 1, 0) if sole else (0, 0, 1))
    vertices = []
    rings = ((.02, .012), (.35, .012), (.68, .010), (.86, .007), (.98, .002), (1, -.002))
    for scale, relief in rings:
        for step in range(count):
            angle = math.tau * step / count
            position = Vector(center) + width_axis * (width * scale * math.cos(angle))
            position += length_axis * (length * scale * math.sin(angle))
            hit, _, _, _ = paw_surface.ray_cast(world_to_body @ position, local_direction, 2)
            if hit is None:
                raise RuntimeError(f"{name} lies outside the paw at {position}")
            vertices.append(body_to_world @ hit - direction * relief)
    faces = [tuple(range(count))]
    for row in range(len(rings) - 1):
        for step in range(count):
            a = row * count + step
            b = row * count + (step + 1) % count
            faces.append((b, a, a + count, b + count))
    end = (len(rings) - 1) * count
    faces.append(tuple(reversed(range(end, end + count))))
    if sole:
        faces = [tuple(reversed(face)) for face in faces]
    return props.mesh(name, vertices, faces, pad_material)


for side, label in ((-1, "R"), (1, "L")):
    add_paw_pad(f"Palm pad.{label}", (side * 1.057, -.7, 1.598), .075, .060)
    add_paw_pad(f"Sole pad.{label}", (side * .301, -.257, -.7), .086, .153, sole=True)

# Reduce the head around the neck while keeping the facial features fitted to it.
head_scale = .86
pivot = Vector((0, -.15, 2.02))
head_matrix = (Matrix.Translation(pivot) @ Matrix.Scale(head_scale, 4)
               @ Matrix.Translation(-pivot))
for vertex in body.data.vertices:
    point = body_to_world @ vertex.co
    weight = max(0, min(1, (point.z - 1.87) / .18))
    weight = weight * weight * (3 - 2 * weight)
    vertex.co = world_to_body @ point.lerp(head_matrix @ point, weight)

# Preserve the expressive ear length while moving both roots with the smaller head.
ear_matrix = Matrix.Diagonal((head_scale, 1, 1, 1))
ear_matrix.translation.z = (2.53 - pivot.z) * (head_scale - 1)
bpy.context.view_layer.update()
for obj in props.model.objects:
    if obj.name.startswith(("Black eye", "Pink nose", "Philtrum", "Soft lip")):
        obj.matrix_world = head_matrix @ obj.matrix_world
    elif obj.name.startswith(("Ear.", "Ear |")):
        obj.matrix_world = ear_matrix @ obj.matrix_world

props.setup_stage()
scene = bpy.context.scene
scene.cycles.samples = 24
scene.render.resolution_x = 1000
scene.render.resolution_y = 1120
scene.view_settings.exposure = -.12
scene["asset_stage"] = "Editable appearance review model"


def view(name, location, target=(0, -.03, 1.80), scale=4.03):
    camera = scene.camera
    camera.location = location
    camera.rotation_euler = (Vector(target) - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.ortho_scale = scale
    scene.render.filepath = str(out / (name + ".png"))


source = out / "WhiteRabbit_v21.blend"
view("Rabbit_Hero", (4.8, -8, 3.3))
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(source))
bpy.ops.render.render(write_still=True)
view("Rabbit_Front", (0, -8, 1.91))
bpy.ops.render.render(write_still=True)
view("Rabbit_Side", (8, -.03, 1.91))
bpy.ops.render.render(write_still=True)
bpy.ops.wm.open_mainfile(filepath=str(source))
assert all(obj.data.materials for obj in bpy.data.collections["Model_WhiteRabbit"].objects)
assert sum(" pad." in obj.name for obj in bpy.data.collections["Model_WhiteRabbit"].objects) == 4
print("WHITE_RABBIT_REVIEW_READY", flush=True)
