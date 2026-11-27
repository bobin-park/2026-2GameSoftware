import bpy
from math import cos, sin, tau
from pathlib import Path
from mathutils import Vector

out = Path(__file__).resolve().parents[2] / "Art/Blender/VillageMeerkat_v04"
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

body = oval("Torso", (0, 0, 1.18), (.38, .285, .70), sand)
oval("Neck", (0, -.01, 1.77), (.234, .224, .34), sand)
oval("Head", (0, -.048, 2.08), (.363, .30, .353), sand)
for side in (-1, 1):
    oval("Upper arm", (side * .49, .01, 1.56), (.31, .127, .122), sand)
    oval("Forearm", (side * .765, .01, 1.56), (.195, .105, .088), sand)
    oval("Palm", (side * .917, .003, 1.56), (.112, .111, .062), sand)
    oval("Leg", (side * .179, .016, .53), (.171, .185, .374), sand, side * .09)
    oval("Hind foot", (side * .195, -.089, .125), (.145, .212, .119), sand)
    for digit in range(4):
        offset = digit - 1.5
        reach = 1.021 - .017 * abs(offset)
        oval("Finger", (side * reach, .003 + offset * .049, 1.555), (.082, .030, .039), sand)
        oval("Toe", (side * .195 + offset * .060, -.277 + .018 * abs(offset), .096),
             (.040, .080, .061), sand)
    oval("Thumb", (side * .937, -.093, 1.531), (.078, .043, .038), sand, side * .24)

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
body.name = "Meerkat body"
for face in body.data.polygons:
    face.use_smooth = True

# Chest coloration follows the body surface.
colors = body.data.color_attributes.new(name="Coat color", type='FLOAT_COLOR', domain='POINT')
bpy.context.view_layer.update()
for vertex, color in zip(body.data.vertices, colors.data):
    x, y, z = body.matrix_world @ vertex.co
    radius = ((x / .26)**2 + ((z - 1.43) / .63)**2)**.5
    weight = max(0, min(1, (1 - radius) * 5)) * max(0, min(1, (-y - .12) * 12))
    color.color = (*[a + (b - a) * weight for a, b in zip(sand.diffuse_color[:3], cream.diffuse_color[:3])], 1)
nodes = sand.node_tree.nodes
attribute = nodes.new('ShaderNodeVertexColor')
attribute.layer_name = "Coat color"
sand.node_tree.links.new(attribute.outputs['Color'], nodes.get("Principled BSDF").inputs['Base Color'])

ear_fur = fur("Golden outer ears", (.48, .28, .125))
pad = fur("Soft brown paw pads", (.31, .158, .105), False)
pad.node_tree.nodes.get("Principled BSDF").inputs["Roughness"].default_value = .72
nail = fur("Warm keratin claws", (.20, .113, .06), False)
for side in (-1, 1):
    oval("Palm pad", (side * .925, .004, 1.503), (.067, .077, .018), pad)
    oval("Sole pad", (side * .195, -.135, .021), (.100, .115, .021), pad)
    for digit in range(4):
        offset = digit - 1.5
        reach = 1.021 - .017 * abs(offset)
        finger_y = .003 + offset * .049
        toe_x = side * .195 + offset * .060
        toe_y = -.277 + .018 * abs(offset)
        oval("Finger pad", (side * (reach + .028), finger_y, 1.522), (.030, .022, .013), pad)
        oval("Finger claw", (side * (reach + .073), finger_y, 1.56), (.035, .016, .015), nail, side * .18)
        oval("Toe pad", (toe_x, toe_y - .027, .043), (.030, .036, .015), pad)
        oval("Toe claw", (toe_x, toe_y - .073, .106), (.019, .039, .017), nail)
oval("Tapered muzzle", (0, -.306, 1.985), (.182, .177, .127), cream)
nose = oval("Nose", (0, -.466, 2.008), (.075, .046, .047), ink)
for vertex in nose.data.vertices:
    vertex.co.x *= 1 + .50 * vertex.co.z
def detailed_ear(side):
    segments = 48
    profile = ((.15, -.008), (.35, -.012), (.52, -.027), (.64, -.048),
               (.76, -.071), (.85, -.076), (.94, -.062), (1, -.035),
               (.99, .003), (.88, .038), (.64, .061), (.31, .073))
    vertices = [(0, -.007, 0)]
    for radius, depth in profile:
        for i in range(segments):
            angle = tau * i / segments
            z = .126 * radius * sin(angle)
            x = .117 * radius * cos(angle) * (1 + .14 * sin(angle))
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
    ear.location = (side * .301, -.026, 2.293)
    mesh.materials.append(ear_fur)
    mesh.materials.append(mask)
    for face, index in zip(mesh.polygons, materials):
        face.material_index = index
        face.use_smooth = True
    subdiv = ear.modifiers.new("High-poly ear surface", 'SUBSURF')
    subdiv.levels = 2
    subdiv.render_levels = 2

for side in (-1, 1):
    detailed_ear(side)
    oval("Eye marking", (side * .139, -.297, 2.158), (.123, .052, .109), mask, -side * .26)
    oval("Eye", (side * .142, -.337, 2.161), (.066, .039, .063), ink)

# A tapered tail sweeps to one side so the quarter-view silhouette stays readable.
curve = bpy.data.curves.new("Tapered tail", 'CURVE')
curve.dimensions = '3D'
curve.bevel_depth = .123
curve.bevel_resolution = 5
curve.use_fill_caps = True
spline = curve.splines.new('BEZIER')
spline.bezier_points.add(4)
for point, (position, radius) in zip(spline.bezier_points, (
    ((0, .205, .81), 1), ((.10, .43, .57), .84), ((.34, .72, .25), .64),
    ((.62, .93, .18), .40), ((.86, 1.03, .205), .06)
)):
    point.co = position
    point.radius = radius
    point.handle_left_type = point.handle_right_type = 'AUTO'
tail = bpy.data.objects.new("Balance tail", curve)
bpy.context.collection.objects.link(tail)
curve.materials.append(ear_fur)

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
bpy.ops.wm.save_as_mainfile(filepath=str(out / "VillageMeerkat_v04.blend"))
bpy.ops.render.render(write_still=True)
camera.location = (2.35, -6.3, -2.45)
camera.rotation_euler = (Vector((0, 0, 1.12)) - camera.location).to_track_quat('-Z', 'Y').to_euler()
scene.render.filepath = str(out / "VillageMeerkat_paw_detail.png")
bpy.ops.render.render(write_still=True)
camera.location = (1.65, -5, 2.65)
camera.rotation_euler = (Vector((0, -.04, 2.19)) - camera.location).to_track_quat('-Z', 'Y').to_euler()
camera.data.ortho_scale = 1.05
scene.render.filepath = str(out / "VillageMeerkat_ear_detail.png")
bpy.ops.render.render(write_still=True)
