import bpy
from pathlib import Path
from mathutils import Vector

root = Path(__file__).resolve().parents[2] / "Art/Blender"
source = root / "VillageBear_Bare_v30" / "VillageBear_Bare_v30.blend"
out = root / "VillageBear_Bare_v31"
out.mkdir(exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(source))
body = bpy.data.objects["Continuous bear body"]
coat = body.data.color_attributes.new(name="Wild coat regions", type='FLOAT_COLOR', domain='POINT')

def smooth(value):
    value = max(0, min(1, value))
    return value * value * (3 - 2 * value)

for vertex, tint in zip(body.data.vertices, coat.data):
    x, y, z = body.matrix_world @ vertex.co
    face = smooth((z - 1.92) / .30) * smooth((-y + .02) / .25)
    mantle = smooth((y + .03) / .31) * smooth((z - .73) / .53) * (1 - smooth((z - 1.87) / .40))
    paw = max(smooth((abs(x) - .84) / .48), smooth((.48 - z) / .34))
    tint.color = (face, mantle, paw, 1)

material = body.data.materials[0]
nodes, links = material.node_tree.nodes, material.node_tree.links
shader = nodes.get("Principled BSDF")
region = nodes.new('ShaderNodeVertexColor')
region.layer_name = coat.name
channels = nodes.new('ShaderNodeSeparateColor')
links.new(region.outputs['Color'], channels.inputs[0])
coords = nodes.new('ShaderNodeTexCoord').outputs['Object']

def noise(label, stretch, frequency, detail):
    scale = nodes.new('ShaderNodeVectorMath')
    scale.operation = 'MULTIPLY'
    scale.inputs[1].default_value = stretch
    links.new(coords, scale.inputs[0])
    graph = nodes.new('ShaderNodeTexNoise')
    graph.label = label
    graph.inputs['Scale'].default_value = frequency
    graph.inputs['Detail'].default_value = detail
    links.new(scale.outputs['Vector'], graph.inputs['Vector'])
    return graph.outputs['Fac']

def mix(factor, a, b, blend='MIX'):
    node = nodes.new('ShaderNodeMixRGB')
    node.blend_type = blend
    for index, value in enumerate((factor, a, b)):
        if isinstance(value, bpy.types.NodeSocket):
            links.new(value, node.inputs[index])
        else:
            node.inputs[index].default_value = value
    return node.outputs[0]

def ramp(signal, points):
    node = nodes.new('ShaderNodeValToRGB')
    gradient = node.color_ramp
    gradient.elements.remove(gradient.elements[1])
    for index, (position, color) in enumerate(points):
        stop = gradient.elements[0] if index == 0 else gradient.elements.new(position)
        stop.position = position
        stop.color = (*color, 1)
    links.new(signal, node.inputs[0])
    return node.outputs['Color']

fibers = noise("Long guard hairs", (9, 8, 1.3), 25, 2)
short = noise("Short facial fur", (7, 7, 5), 36, 2)
clumps = noise("Irregular coat clumps", (2.8, 2.8, .85), 11, 3)
grain = mix(channels.outputs['Red'], fibers, short)
variation = mix(.30, grain, clumps)
streaks = ramp(variation, [
    (.23, (.36, .27, .20)), (.49, (.75, .66, .55)), (.66, (1.16, 1.06, .88)),
    (.81, (1.40, 1.29, 1.08)),
])
base = shader.inputs['Base Color']
base_color = base.links[0].from_socket
coat_color = mix(.82, base_color, streaks, 'MULTIPLY')
coat_color = mix(channels.outputs['Green'], coat_color, (.61, .59, .55, 1), 'MULTIPLY')
coat_color = mix(channels.outputs['Blue'], coat_color, (.52, .47, .42, 1), 'MULTIPLY')
pad = next(node for node in nodes if node.type == 'VERTEX_COLOR' and node.layer_name == "Paw pad coverage")
links.new(mix(pad.outputs['Color'], coat_color, base_color), base)

old_normal = shader.inputs['Normal'].links[0].from_socket
height = mix(pad.outputs['Color'], variation, (.5, .5, .5, 1))
bump = nodes.new('ShaderNodeBump')
bump.label = "Fine guard hair relief"
bump.inputs['Strength'].default_value = .24
bump.inputs['Distance'].default_value = .006
links.new(height, bump.inputs['Height'])
links.new(old_normal, bump.inputs['Normal'])
links.new(bump.outputs['Normal'], shader.inputs['Normal'])

scene = bpy.context.scene
camera = scene.camera
bpy.context.preferences.filepaths.save_version = 0
scene.render.filepath = str(out / "VillageBear_preview.png")
bpy.ops.wm.save_as_mainfile(filepath=str(out / "VillageBear_Bare_v31.blend"))
bpy.ops.render.render(write_still=True)
target = Vector((0, .09, 1.91))
camera.location = target + Vector((2.6, 2.9, .56))
camera.rotation_euler = (target-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.ortho_scale = 1.90
scene.render.filepath = str(out / "VillageBear_coat_detail.png")
bpy.ops.render.render(write_still=True)
