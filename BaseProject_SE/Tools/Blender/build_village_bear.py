import bpy
import sys
from math import cos, pi, sin, tau
from pathlib import Path
from mathutils import Vector
from mathutils.bvhtree import BVHTree

bare = "--bare" in sys.argv
t_pose = "--t-pose" in sys.argv
fuller_underarms = "--fuller-underarms" in sys.argv or t_pose
even_arms = "--even-arms" in sys.argv or fuller_underarms
open_underarms = "--open-underarms" in sys.argv or even_arms
raise_arms = "--raise-arms" in sys.argv or open_underarms
slim_arms = "--slim-arms" in sys.argv or raise_arms
narrow_torso = "--narrow-torso" in sys.argv or slim_arms
slim_neck = "--slim-neck" in sys.argv or narrow_torso
wild_fur = "--wild-fur" in sys.argv or slim_neck
shorten_arm_join = "--shorten-arm-join" in sys.argv or wild_fur
separate_arms = "--separate-arms" in sys.argv or shorten_arm_join
refine_belly = "--refine-belly" in sys.argv or separate_arms
refine_paws = "--refine-paws" in sys.argv or refine_belly
refine_muzzle = "--refine-muzzle" in sys.argv or refine_paws
refine_ears = "--refine-ears" in sys.argv or refine_muzzle
refine_limbs = "--refine-limbs" in sys.argv or refine_ears
smooth_body = "--smooth-body" in sys.argv or refine_limbs
bare = bare or smooth_body
version = "VillageBear_Bare_v02" if smooth_body else ("VillageBear_Bare_v01" if bare else "VillageBear_v01")
if refine_limbs:
    version = "VillageBear_Bare_v03"
if refine_ears:
    version = "VillageBear_Bare_v04"
if refine_muzzle:
    version = "VillageBear_Bare_v05"
if refine_paws:
    version = "VillageBear_Bare_v06"
if refine_belly:
    version = "VillageBear_Bare_v07"
if separate_arms:
    version = "VillageBear_Bare_v08"
if shorten_arm_join:
    version = "VillageBear_Bare_v09"
if wild_fur:
    version = "VillageBear_Bare_v10"
if slim_neck:
    version = "VillageBear_Bare_v11"
if narrow_torso:
    version = "VillageBear_Bare_v12"
if slim_arms:
    version = "VillageBear_Bare_v13"
if raise_arms:
    version = "VillageBear_Bare_v14"
if open_underarms:
    version = "VillageBear_Bare_v15"
if even_arms:
    version = "VillageBear_Bare_v16"
if fuller_underarms:
    version = "VillageBear_Bare_v17"
if t_pose:
    version = "VillageBear_Bare_v21"
out = Path(__file__).resolve().parents[2] / "Art/Blender" / version
out.mkdir(parents=True, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)

def material(name, rgb):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*rgb, 1)
    return mat

fur = material("Chestnut fur", (.26, .10, .044))
honey = material("Honey muzzle", (.66, .36, .17))
dark = material("Espresso", (.028, .014, .011))
cream = material("Oat linen", (.82, .65, .38))
green = material("Pine wool", (.075, .25, .17))
trim = material("Moss trim", (.21, .39, .22))
gold = material("Brass", (.74, .42, .11))
red = material("Berry scarf", (.49, .10, .073))

def oval(name, p, size, mat, tilt=0):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=20, ring_count=12, location=p)
    obj = bpy.context.object
    obj.name = name
    obj.scale = size
    obj.rotation_euler.y = tilt
    obj.data.materials.append(mat)
    for face in obj.data.polygons:
        face.use_smooth = True
    return obj

oval("Wool vest", (0, 0, 1.21), (.69, .43, .73), green)
oval("Linen front", (0, -.355, 1.25), (.38, .103, .58), cream)
oval("Head", (0, -.025, 2.14), (.58, .47, .49), fur)
if refine_muzzle:
    muzzle = oval("Soft muzzle", (0, -.414, 2.005), (.305, .184, .174), honey)
    for vertex in muzzle.data.vertices:
        vertex.co.x *= 1 + .15 * vertex.co.z

    nose = oval("Rounded triangular nose", (0, -.584, 2.079), (.122, .054, .074), dark)
    for vertex in nose.data.vertices:
        vertex.co.x *= 1 + .53 * vertex.co.z

    def muzzle_line(name, points, thickness):
        curve = bpy.data.curves.new(name, 'CURVE')
        curve.dimensions = '3D'
        curve.bevel_depth = thickness
        curve.bevel_resolution = 3
        spline = curve.splines.new('POLY')
        spline.points.add(len(points) - 1)
        for point, (x, z, width) in zip(spline.points, points):
            height = (z - 2.005) / .174
            horizontal = x / (.305 * (1 + .15 * height))
            depth = -.414 - .184 * max(0, 1 - horizontal**2 - height**2)**.5
            point.co = (x, depth - .003, z, 1)
            point.radius = width
        obj = bpy.data.objects.new(name, curve)
        bpy.context.collection.objects.link(obj)
        curve.materials.append(dark)

    for side in (-1, 1):
        smile = []
        for i in range(17):
            t = i / 16
            smile.append((side * .151 * t, 1.977 - .031 * sin(t * 3.14159) + .008 * t,
                          1 - .83 * t**3))
        muzzle_line("Tapered smile", smile, .010)
    muzzle_line("Nose to mouth", [(0, 1.977 + .047 * i / 8, .70) for i in range(9)], .009)
else:
    oval("Muzzle", (0, -.414, 2.00), (.30, .175, .195), honey)
    oval("Nose", (0, -.557, 2.082), (.119, .062, .072), dark)
    oval("Smile", (0, -.56, 1.955), (.105, .025, .023), dark)
oval("Scarf collar", (0, 0, 1.76), (.46, .39, .125), red)
oval("Scarf knot", (.23, -.35, 1.70), (.133, .095, .135), red)
oval("Scarf end", (.31, -.38, 1.52), (.098, .060, .23), red, -.23)
oval("Tail", (0, .39, .79), (.17, .16, .16), fur)
def sculpted_ear(side):
    segments = 40
    profile = ((.24, -.040), (.52, -.054), (.69, -.095), (.84, -.135),
               (.95, -.113), (1, -.057), (.96, .015), (.76, .086), (.40, .117))
    vertices = [(0, -.035, 0)]
    for radius, depth in profile:
        for i in range(segments):
            angle = tau * i / segments
            x = .202 * radius * cos(angle) * (1 + .17 * sin(angle))
            z = .216 * radius * sin(angle)
            vertices.append((x + side * z * .23, depth + side * x * .32, z))
    back = len(vertices)
    vertices.append((0, .126, 0))
    faces = []
    for i in range(segments):
        j = (i + 1) % segments
        faces.append((0, i + 1, j + 1))
        for ring in range(len(profile) - 1):
            start = 1 + ring * segments
            faces.append((start + i, start + segments + i, start + segments + j, start + j))
        start = 1 + (len(profile) - 1) * segments
        faces.append((start + i, back, start + j))

    mesh = bpy.data.meshes.new("Sculpted bear ear")
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    ear = bpy.data.objects.new("Sculpted ear L" if side < 0 else "Sculpted ear R", mesh)
    bpy.context.collection.objects.link(ear)
    ear.location = (side * .417, -.034, 2.505)
    mesh.materials.append(fur)
    mesh.materials.append(honey)
    for face in mesh.polygons:
        face.material_index = int(face.index % (len(profile) + 1) <= 2)
        face.use_smooth = True

for side in (-1, 1):
    if refine_ears:
        sculpted_ear(side)
    else:
        oval("Round ear", (side*.43, -.013, 2.53), (.19, .13, .195), fur)
        oval("Ear inset", (side*.43, -.12, 2.535), (.118, .040, .116), honey)
    oval("Eye", (side*.225, -.429, 2.248), (.064, .038, .079), dark)
    oval("Catchlight", (side*.225-.017, -.462, 2.273), (.016, .010, .018), cream)
    oval("Brow", (side*.225, -.411, 2.361), (.099, .035, .026), fur, side*.19)
    oval("Sleeve", (side*.635, 0, 1.22), (.225, .27, .43), green, -side*.29)
    oval("Paw", (side*.755, -.045, .87), (.197, .218, .236), fur)
    oval("Leg", (side*.29, .015, .52), (.254, .29, .35), fur)
    oval("Boot", (side*.30, -.115, .196), (.269, .38, .196), dark)
    oval("Vest pocket", (side*.322, -.368, 1.006), (.15, .052, .13), trim)
for z in (1.05, 1.24, 1.43):
    oval("Brass button", (0, -.458, z), (.045, .022, .047), gold)

if bare:
    clothing = ("Wool vest", "Linen front", "Scarf", "Sleeve", "Boot", "Vest pocket", "Brass button")
    for obj in list(bpy.data.objects):
        if obj.name.startswith(clothing):
            bpy.data.objects.remove(obj, do_unlink=True)

    torso = oval("Torso", (0, .015, 1.20), (.65, .42, .73), fur)
    if narrow_torso:
        for vertex in torso.data.vertices:
            height = torso.location.z + torso.scale.z * vertex.co.z
            t = max(0, 1 - abs(height - 1.46) / .38)
            vertex.co.x *= 1 - .21 * t * t * (3 - 2 * t)
    oval("Neck", (0, 0, 1.73), (.40, .34, .35), fur)
    belly = material("Warm belly fur", (.43, .209, .09))
    if not refine_belly:
        oval("Belly fur", (0, -.29, 1.19), (.40, .15, .49), belly)
    for side in (-1, 1):
        oval("Arm", (side*.59, .005, 1.25), (.224, .247, .45), fur, -side*.34)
        oval("Foot", (side*.30, -.115, .19), (.254, .35, .19), fur)

if smooth_body:
    if refine_limbs:
        for side, suffix in ((-1, ""), (1, ".001")):
            paw = bpy.data.objects["Paw" + suffix]
            paw.location.x = side * (.87 if separate_arms else .73)
            paw.scale = (.178, .196, .228)
            if slim_arms:
                paw.location.x = side * .817
                paw.scale.x *= .90
                paw.scale.y *= .94
            paw.rotation_euler.y = -side * .17
            if separate_arms:
                arm = bpy.data.objects["Arm" + suffix]
                arm.location.x = side * .671
                arm.rotation_euler.y = -side * .47
                if shorten_arm_join:
                    arm.location.x = side * .725
                    arm.rotation_euler.y = -side * .60
                    arm.scale.x = .191
                if narrow_torso:
                    arm.rotation_euler.y = -side * .68
                if slim_arms:
                    arm.location.x = side * .687
                    arm.scale.x *= .88
                    arm.scale.y *= .94
            elbow_x = .804 if separate_arms else .692
            forearm_width = (.151, .180, .245) if slim_arms else (.176, .198, .245)
            if even_arms:
                arm.scale.x *= .92
                arm.scale.y *= .79
                forearm_width = (.155, .161, .245)
            if fuller_underarms:
                for vertex in arm.data.vertices:
                    weight = max(0, 1 - abs(vertex.co.z - .48) / .62)
                    vertex.co.x *= 1 + .37 * weight
                    vertex.co.y *= 1 + .42 * weight
            if slim_arms:
                elbow_x = .752
            oval("Forearm", (side * elbow_x, -.020, 1.008), forearm_width, fur, -side*.27)
            foot = bpy.data.objects["Foot" + suffix]
            foot.location.y = -.089
            foot.scale = (.238, .323, .19)
            oval("Ankle", (side*.295, -.02, .327), (.211, .241, .212), fur)

    if refine_paws:
        claw = material("Warm horn claws", (.27, .155, .081))
        for side, suffix in ((-1, ""), (1, ".001")):
            foot = bpy.data.objects["Foot" + suffix]
            foot.scale = (.249, .333, .192)
            for vertex in foot.data.vertices:
                vertex.co.z = max(-.79, vertex.co.z)
                vertex.co.x *= 1 - .19 * vertex.co.y
            foot.location.z = .152
            paw = bpy.data.objects["Paw" + suffix]
            paw.scale.x *= 1.04
            for i in range(4):
                offset = i - 1.5
                toe_x = side * .30 + offset * .094
                toe_y = -.366 + .025 * abs(offset)
                oval("Hind toe", (toe_x, toe_y, .103), (.063, .089, .072), fur)
                nail = oval("Hind claw", (toe_x, toe_y - .073, .102), (.025, .052, .026), claw)
                nail.rotation_euler.x = .23

                digit_x = paw.location.x + offset * (.058 if slim_arms else .064)
                digit_z = .725 + .014 * abs(offset)
                oval("Fore toe", (digit_x, -.113, digit_z), (.045, .075, .073), fur)
                nail = oval("Fore claw", (digit_x, -.173, digit_z - .027), (.019, .032, .042), claw)
                nail.rotation_euler.x = .40

    if raise_arms:
        raised_parts = ("Arm", "Forearm", "Paw", "Fore toe", "Fore claw")
        for obj in bpy.context.scene.objects:
            if obj.name.split(".")[0] in raised_parts:
                obj.location.z += .085

    if open_underarms and not t_pose:
        bpy.context.view_layer.update()
        for side, suffix in ((-1, ""), (1, ".001")):
            for name in ("Arm", "Forearm", "Paw"):
                limb = bpy.data.objects[name + suffix]
                to_world = limb.matrix_world.copy()
                to_local = to_world.inverted()
                for vertex in limb.data.vertices:
                    point = to_world @ vertex.co
                    t = max(0, min(1, (1.65 - point.z) / .24))
                    point.x += side * .145 * t * t * (3 - 2 * t)
                    vertex.co = to_local @ point
        for obj in bpy.context.scene.objects:
            if obj.name.split(".")[0] in ("Fore toe", "Fore claw"):
                obj.location.x += .145 if obj.location.x > 0 else -.145

    if t_pose:
        # Continuous cross-sections avoid the shoulder and elbow bulges of overlapping ellipsoids.
        profiles = ((.36, .07, .07), (.44, .183, .166), (.53, .184, .166),
                    (.68, .180, .164), (.85, .175, .160), (1.02, .170, .155),
                    (1.16, .162, .150), (1.25, .151, .142), (1.32, .105, .104))
        segments = 48
        for side, suffix in ((-1, ""), (1, ".001")):
            bpy.data.objects.remove(bpy.data.objects["Arm" + suffix], do_unlink=True)
            bpy.data.objects.remove(bpy.data.objects["Forearm" + suffix], do_unlink=True)
            vertices = []
            for x, height, depth in profiles:
                for segment in range(segments):
                    angle = tau * segment / segments
                    vertices.append((side * x, .005 + depth * cos(angle), 1.52 + height * sin(angle)))
            faces = [tuple(reversed(range(segments)))]
            for row in range(len(profiles) - 1):
                for segment in range(segments):
                    a = row * segments + segment
                    b = row * segments + (segment + 1) % segments
                    faces.append((a, b, b + segments, a + segments))
            end = (len(profiles) - 1) * segments
            faces.append(tuple(range(end, end + segments)))
            if side < 0:
                faces = [tuple(reversed(face)) for face in faces]
            mesh = bpy.data.meshes.new("Continuous arm profile")
            mesh.from_pydata(vertices, [], faces)
            mesh.update()
            arm = bpy.data.objects.new("Arm" + suffix, mesh)
            bpy.context.scene.collection.objects.link(arm)
            mesh.materials.append(fur)

            paw = bpy.data.objects["Paw" + suffix]
            paw.location = (side * 1.20, -.020, 1.52)
            paw.rotation_euler.y = side * pi / 2
            paw.scale = (.155, .156, .239)

        toes = sorted((obj for obj in bpy.context.scene.objects
                       if obj.name.split(".")[0] == "Fore toe"), key=lambda obj: obj.location.x)
        claws = sorted((obj for obj in bpy.context.scene.objects
                        if obj.name.split(".")[0] == "Fore claw"), key=lambda obj: obj.location.x)
        for index, (digit, nail) in enumerate(zip(toes, claws)):
            side = -1 if index < 4 else 1
            offset = index % 4 - 1.5
            reach = 1.344 - .022 * abs(offset)
            z = 1.52 + offset * .048
            digit.location = (side * reach, -.042, z)
            digit.scale = (.081, .064, .042)
            nail.location = (side * (reach + .047), -.092, z)
            nail.rotation_euler = (0, 0, 0)
            nail.scale = (.036, .024, .020)

    parts = ("Head", "Torso", "Neck", "Arm", "Forearm", "Paw", "Leg", "Ankle",
             "Foot", "Tail", "Hind toe", "Fore toe")
    bpy.ops.object.select_all(action='DESELECT')
    for obj in bpy.data.objects:
        if obj.name.split(".")[0] in parts:
            obj.select_set(True)
    bpy.context.view_layer.objects.active = bpy.data.objects["Torso"]
    bpy.ops.object.join()
    body = bpy.context.object
    body.name = "Continuous bear body"
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if slim_neck:
        for vertex in body.data.vertices:
            height = vertex.co.z + body.location.z
            t = max(0, 1 - abs(height - 1.72) / .29)
            blend = t * t * (3 - 2 * t)
            vertex.co.x *= 1 - .16 * blend
            vertex.co.y *= 1 - .08 * blend
    body.data.remesh_voxel_size = .013
    bpy.ops.object.voxel_remesh()
    smooth = body.modifiers.new("Soften limb transitions", 'SMOOTH')
    smooth.factor = .95
    smooth.iterations = 40 if refine_limbs else 24
    bpy.ops.object.modifier_apply(modifier=smooth.name)
    for face in body.data.polygons:
        face.use_smooth = True

if refine_belly:
    for obj in bpy.context.scene.objects:
        if obj.type not in {'MESH', 'CURVE'}:
            continue
        if obj.type == 'CURVE':
            bpy.ops.object.select_all(action='DESELECT')
            obj.select_set(True)
            bpy.context.view_layer.objects.active = obj
            bpy.ops.object.convert(target='MESH')
        colors = obj.data.color_attributes.new(name="Fur tint", type='FLOAT_COLOR', domain='POINT')
        obj.data.color_attributes.active_color = colors
        base = obj.data.materials[0].diffuse_color[:3]
        inner = belly.diffuse_color[:3]
        for vertex, color in zip(obj.data.vertices, colors.data):
            weight = 0
            if obj == body:
                x, y, z = obj.matrix_world @ vertex.co
                u, v = x / .405, (z - 1.21) / .51
                radius = (u * u + v * v)**.5
                edge = 1 + .026 * sin(z * 114 + x * 47) + .022 * sin(z * 37 - x * 41)
                weight = max(0, min(1, (edge - radius) / .16)) if y < -.24 else 0
                weight = weight * weight * (3 - 2 * weight)
            color.color = (*[a + (b - a) * weight for a, b in zip(base, inner)], 1)
        if obj != body:
            for face in obj.data.polygons:
                for vertex_index in face.vertices:
                    colors.data[vertex_index].color = obj.data.materials[face.material_index].diffuse_color

    painted = fur.copy()
    painted.name = "Body fur with belly coloration"
    painted.use_nodes = True
    nodes = painted.node_tree.nodes
    tint = nodes.new('ShaderNodeVertexColor')
    tint.layer_name = "Fur tint"
    shader = nodes.get("Principled BSDF")
    shader.inputs["Roughness"].default_value = .83
    painted.node_tree.links.new(tint.outputs["Color"], shader.inputs["Base Color"])
    body.data.materials[0] = painted

scene = bpy.context.scene
bpy.ops.object.camera_add(location=(4, -7, 3.55))
camera = bpy.context.object
camera.rotation_euler = (Vector((0, 0, 1.34)) - camera.location).to_track_quat('-Z', 'Y').to_euler()
camera.data.type = 'ORTHO'
camera.data.ortho_scale = 3.35
scene.camera = camera
scene.render.engine = 'BLENDER_WORKBENCH'
shade = scene.display.shading
shade.light = 'STUDIO'
shade.color_type = 'VERTEX' if refine_belly else 'MATERIAL'
shade.show_cavity = True
shade.cavity_type = 'BOTH'
scene.render.film_transparent = True
scene.render.resolution_x = 800
scene.render.resolution_y = 800
scene.render.resolution_percentage = 100
if wild_fur:
    for mat in (fur, honey, painted):
        mat.use_nodes = True
        nodes = mat.node_tree.nodes
        links = mat.node_tree.links
        shader = nodes.get("Principled BSDF")
        shader.inputs["Roughness"].default_value = .86
        coord = nodes.new('ShaderNodeTexCoord')
        stretch = nodes.new('ShaderNodeVectorMath')
        stretch.operation = 'MULTIPLY'
        stretch.inputs[1].default_value = (8, 8, 1.45)
        links.new(coord.outputs['Object'], stretch.inputs[0])
        grain = nodes.new('ShaderNodeTexNoise')
        grain.inputs['Scale'].default_value = 30
        grain.inputs['Detail'].default_value = 2
        links.new(stretch.outputs['Vector'], grain.inputs['Vector'])
        patches = nodes.new('ShaderNodeTexNoise')
        patches.inputs['Scale'].default_value = 5
        links.new(coord.outputs['Object'], patches.inputs['Vector'])
        mix_noise = nodes.new('ShaderNodeMixRGB')
        mix_noise.inputs[0].default_value = .33
        links.new(grain.outputs['Fac'], mix_noise.inputs[1])
        links.new(patches.outputs['Fac'], mix_noise.inputs[2])
        ramp = nodes.new('ShaderNodeValToRGB')
        ramp.color_ramp.elements[0].position = .23
        ramp.color_ramp.elements[0].color = (.13, .086, .052, 1)
        ramp.color_ramp.elements[1].position = .78
        ramp.color_ramp.elements[1].color = (1, .86, .65, 1)
        mid = ramp.color_ramp.elements.new(.53)
        mid.color = (.52, .43, .33, 1)
        links.new(mix_noise.outputs[0], ramp.inputs[0])
        multiply = nodes.new('ShaderNodeMixRGB')
        multiply.blend_type = 'MULTIPLY'
        multiply.inputs[0].default_value = .86
        multiply.inputs[1].default_value = mat.diffuse_color
        if mat == painted:
            links.new(tint.outputs["Color"], multiply.inputs[1])
        links.new(ramp.outputs[0], multiply.inputs[2])
        links.new(multiply.outputs[0], shader.inputs["Base Color"])
        bump = nodes.new('ShaderNodeBump')
        bump.inputs['Strength'].default_value = .27
        bump.inputs['Distance'].default_value = .012
        links.new(grain.outputs['Fac'], bump.inputs['Height'])
        links.new(bump.outputs['Normal'], shader.inputs['Normal'])

    for mat in bpy.data.materials:
        if mat in (fur, honey, painted) or not mat.users:
            continue
        mat.use_nodes = True
        shader = mat.node_tree.nodes.get("Principled BSDF")
        shader.inputs["Base Color"].default_value = mat.diffuse_color
        shader.inputs["Roughness"].default_value = .36 if mat == dark else .64

    def area(name, location, power, size, color):
        bpy.ops.object.light_add(type='AREA', location=location)
        lamp = bpy.context.object
        lamp.name = name
        lamp.rotation_euler = (Vector((0, 0, 1.35)) - lamp.location).to_track_quat('-Z', 'Y').to_euler()
        lamp.data.energy = power
        lamp.data.size = size
        lamp.data.color = color

    area("Soft daylight", (1, -4, 5), 430, 4, (1, .91, .77))
    area("Sky fill", (-4, -2, 3), 270, 4, (.76, .85, 1))
    area("Warm rim", (2, 3, 4), 470, 3, (1, .85, .65))
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 24
    scene.cycles.use_denoising = True
if t_pose:
    bpy.context.view_layer.update()
    surface = BVHTree.FromObject(body, bpy.context.evaluated_depsgraph_get())
    body_matrix = body.matrix_world.copy()
    inverse = body_matrix.inverted()
    direction = (inverse.to_3x3() @ Vector((0, 1, 0))).normalized()
    for nail in bpy.context.scene.objects:
        if nail.name.split(".")[0] != "Fore claw":
            continue
        side = 1 if nail.location.x > 0 else -1
        origin = inverse @ Vector((side * 2, -.025, nail.location.z))
        inward = (inverse.to_3x3() @ Vector((-side, 0, 0))).normalized()
        hit, _, _, _ = surface.ray_cast(origin, inward, 1.2)
        if hit is None:
            raise RuntimeError(f"Claw outside palm: {nail.name}")
        nail.location = body_matrix @ hit + Vector((side * .016, 0, 0))

    pad_material = material("Warm charcoal-brown paw pad", (.205, .094, .072))
    pad_material.use_nodes = True
    nodes = pad_material.node_tree.nodes
    links = pad_material.node_tree.links
    shader = nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = pad_material.diffuse_color
    shader.inputs["Roughness"].default_value = .58
    noise = nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 65
    noise.inputs["Detail"].default_value = 2
    bump = nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = .20
    bump.inputs["Distance"].default_value = .0025
    links.new(noise.outputs["Fac"], bump.inputs["Height"])
    links.new(bump.outputs["Normal"], shader.inputs["Normal"])

    def paw_pad(name, side, center_x, center_z, width, height, relief):
        count = 32
        vertices = []
        for scale, lift in ((.015, relief), (.35, relief), (.68, relief * .90),
                            (.86, relief * .63), (.97, relief * .24), (1, -.0018)):
            for index in range(count):
                angle = tau * index / count
                x = side * (center_x + width * scale * cos(angle))
                z = center_z + height * scale * sin(angle)
                origin = inverse @ Vector((x, -1, z))
                hit, _, _, _ = surface.ray_cast(origin, direction, 2)
                if hit is None:
                    raise RuntimeError(f"Pad outside palm at {x}, {z}")
                vertices.append(body_matrix @ hit + Vector((0, -lift, 0)))
        faces = [tuple(range(count))]
        for row in range(5):
            for index in range(count):
                a = row * count + index
                b = row * count + (index + 1) % count
                faces.append((b, a, a + count, b + count))
        if side < 0:
            faces = [tuple(reversed(face)) for face in faces]
        mesh = bpy.data.meshes.new(name)
        mesh.from_pydata(vertices, [], faces)
        mesh.update()
        pad = bpy.data.objects.new(name, mesh)
        bpy.context.scene.collection.objects.link(pad)
        pad.parent = body
        pad.matrix_parent_inverse = inverse
        mesh.materials.append(pad_material)
        for polygon in mesh.polygons:
            polygon.use_smooth = True

    for side, label in ((-1, "R"), (1, "L")):
        paw_pad("Palm pad." + label, side, 1.125, 1.52, .083, .072, .015)

bpy.ops.object.select_all(action='DESELECT')
scene.render.filepath = str(out / "VillageBear_preview.png")
if t_pose:
    bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(out / (version + ".blend")))
bpy.ops.render.render(write_still=True)

if t_pose:
    camera.location = (0, -8, 1.34)
    camera.rotation_euler = (Vector((0, 0, 1.34)) - camera.location).to_track_quat("-Z", "Y").to_euler()
    scene.render.filepath = str(out / "VillageBear_front.png")
    bpy.ops.render.render(write_still=True)
if t_pose:
    target = Vector((1.24, -.11, 1.52))
    camera.location = target + Vector((.38, -2.4, .19))
    camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.ortho_scale = .53
    scene.render.filepath = str(out / "VillageBear_paw_detail.png")
    bpy.ops.render.render(write_still=True)