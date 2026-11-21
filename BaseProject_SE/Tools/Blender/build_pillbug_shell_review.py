"""Build the editable pillbug shell crafting prop and its review renders."""
import math
from pathlib import Path
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as props


def outer_cuticle():
    mat = props.material("Outer shell | moss and graphite", (.125, .151, .117), roughness=.43)
    nodes = mat.node_tree.nodes
    links = mat.node_tree.links
    shader = nodes["Principled BSDF"]
    shader.inputs["Coat Weight"].default_value = .19
    shader.inputs["Coat Roughness"].default_value = .36
    coordinates = nodes.new("ShaderNodeTexCoord")
    stain = nodes.new("ShaderNodeTexNoise")
    stain.inputs["Scale"].default_value = 7
    stain.inputs["Detail"].default_value = 6
    links.new(coordinates.outputs["Object"], stain.inputs["Vector"])
    tones = nodes.new("ShaderNodeValToRGB")
    tones.color_ramp.elements[0].position = .22
    tones.color_ramp.elements[0].color = (.025, .031, .029, 1)
    tones.color_ramp.elements[1].position = .79
    tones.color_ramp.elements[1].color = (.120, .140, .083, 1)
    tones.color_ramp.elements.new(.52).color = (.067, .078, .065, 1)
    links.new(stain.outputs["Fac"], tones.inputs[0])

    # The worn edge follows the actual plate UVs, including the chipped outline.
    split = nodes.new("ShaderNodeSeparateXYZ")
    links.new(coordinates.outputs["UV"], split.inputs[0])
    wear = nodes.new("ShaderNodeMapRange")
    wear.inputs["From Max"].default_value = .088
    wear.inputs["To Min"].default_value = .62
    wear.inputs["To Max"].default_value = 0
    links.new(split.outputs["Y"], wear.inputs["Value"])
    edge = nodes.new("ShaderNodeMixRGB")
    links.new(wear.outputs["Result"], edge.inputs[0])
    links.new(tones.outputs["Color"], edge.inputs[1])
    edge.inputs[2].default_value = (.210, .224, .164, 1)
    links.new(edge.outputs[0], shader.inputs["Base Color"])

    pores = nodes.new("ShaderNodeTexVoronoi")
    pores.inputs["Scale"].default_value = 155
    links.new(coordinates.outputs["Object"], pores.inputs["Vector"])
    grain = nodes.new("ShaderNodeTexNoise")
    grain.inputs["Scale"].default_value = 93
    grain.inputs["Detail"].default_value = 3.5
    links.new(coordinates.outputs["Object"], grain.inputs["Vector"])
    relief = nodes.new("ShaderNodeMath")
    relief.operation = "MULTIPLY_ADD"
    links.new(pores.outputs["Distance"], relief.inputs[0])
    relief.inputs[1].default_value = .34
    links.new(grain.outputs["Fac"], relief.inputs[2])
    bump = nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = .21
    bump.inputs["Distance"].default_value = .009
    links.new(relief.outputs[0], bump.inputs["Height"])
    links.new(bump.outputs[0], shader.inputs["Normal"])
    return mat


def make_plate(index, start, end, breadth, rise, top, underside, edge):
    columns, rows = 73, 21
    vertices = []
    uv = []
    for row in range(rows):
        u = row / (rows - 1)
        for column in range(columns):
            v = column / (columns - 1)
            t = v * 2 - 1
            theta = t * 1.35
            across = math.sin(theta)
            flare = 1 - .12*u
            if index == 0:
                flare *= .90 + .10 * math.sin(math.pi*u*.5)
            x = breadth * across * flare + .015 * math.sin(index*.83+u)
            y = start + (end-start)*u + (1-u)*abs(t)**1.7*(.31 if index == 0 else .113)
            ridge = max(0, (math.cos(theta)-math.cos(1.35)) / (1-math.cos(1.35)))
            chip = 0
            if index == 0:
                chip = .058*math.exp(-((t+.26)/.045)**2) + .036*math.exp(-((t-.81)/.030)**2)
            elif index == 2:
                chip = .025*math.exp(-((t+.72)/.049)**2)
            y += (1-u)**5 * chip
            y += (.013*math.sin(t*10 + index*1.1) + .008*t) * (1-u)**2
            lip = (.020 + .008*ridge) * (1-u)**2.3
            front_dome = 1 - .79*(1-u)**4 if index == 0 else 1
            z = .038 + .020*index + rise*ridge*front_dome*(.98 + .02*math.cos(u*math.tau)) + lip
            z -= chip * (1-u)**5 * .40
            z += .009*math.sin(3*theta + u*1.8 + index) * ridge
            vertices.append((x, y, z))
            uv.append((v, u))
    faces = [(a, a+1, a+columns+1, a+columns)
             for row in range(rows-1) for col in range(columns-1)
             for a in (row*columns+col,)]
    plate = props.mesh(f"Shell plate {index+1:02d}", vertices, faces, top)
    plate.data.materials.append(underside)
    plate.data.materials.append(edge)
    texture_uv = plate.data.uv_layers.active
    for loop in plate.data.loops:
        texture_uv.data[loop.index].uv = uv[loop.vertex_index]
    thickness = plate.modifiers.new("Hollow chitin wall", "SOLIDIFY")
    thickness.thickness = .028
    thickness.offset = -1
    thickness.material_offset = 1
    thickness.material_offset_rim = 2
    bevel = plate.modifiers.new("Rounded worn edges", "BEVEL")
    bevel.width = .008
    bevel.segments = 3
    bevel.limit_method = "ANGLE"
    return plate


def aim(camera, position, target, width):
    camera.location = position
    camera.rotation_euler = (Vector(target) - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.ortho_scale = width


props.start("PillbugShell")
outer = outer_cuticle()
inner = props.material("Underside | dark layered chitin", (.033, .041, .028), roughness=.61)
rim = props.material("Chipped edges | worn sage chitin", (.151, .162, .106), roughness=.49)
for index, shape in enumerate([
    (-.98, -.29, .595, .397),
    (-.47, .14, .61, .405),
    (-.02, .55, .570, .410),
    (.38, .87, .484, .396),
]):
    make_plate(index, *shape, outer, inner, rim)
props.setup_stage()
scene = bpy.context.scene
depsgraph = bpy.context.evaluated_depsgraph_get()
ground = bpy.data.objects["Review floor NOT EXPORT"]
ground.location.z = min((plate.matrix_world @ Vector(corner)).z
                        for obj in props.model.objects for plate in (obj.evaluated_get(depsgraph),)
                        for corner in plate.bound_box) - .003
scene.render.resolution_x = 1240
scene.render.resolution_y = 920
scene.cycles.samples = 32
scene.view_settings.exposure = -.13
scene.camera.data.lens = 55
folder = props.ROOT / "Art/Blender/PillbugShell_v02"
folder.mkdir(parents=True, exist_ok=True)
scene.render.filepath = str(folder / "PillbugShell_Review.png")
aim(scene.camera, (3.6, -5.8, 4.5), (0, 0, .24), 2.47)
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(folder / "PillbugShell_v02.blend"))
bpy.ops.render.render(write_still=True)
scene.render.resolution_percentage = 72
scene.cycles.samples = 24
scene.render.filepath = str(folder / "PillbugShell_Underside.png")
aim(scene.camera, (3.6, 5, 1.11), (0, .07, .22), 2.37)
bpy.ops.render.render(write_still=True)
print("PILLBUG_SHELL_REVIEW_READY", flush=True)
