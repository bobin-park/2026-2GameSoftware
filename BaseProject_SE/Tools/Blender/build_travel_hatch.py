"""Build the shared travel hatch mesh and optionally render it to a PNG."""

import argparse
import math
from pathlib import Path
import random
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_environment_meshes as exporter


def linear(value):
    return value / 12.92 if value <= .04045 else ((value + .055) / 1.055) ** 2.4


def finish(name, color):
    obj = bpy.context.object
    obj.name = name
    rgb = tuple(linear(value) for value in color)
    obj.color = (*rgb, 1)
    colors = obj.data.color_attributes.new(name="Color", type="FLOAT_COLOR", domain="POINT")
    for vertex in colors.data:
        vertex.color = obj.color
    obj.data.attributes.new(name="sway_weight", type="FLOAT", domain="POINT")
    return obj


def box(name, location, size, color, bevel):
    bpy.ops.mesh.primitive_cube_add(size=1, location=location)
    obj = bpy.context.object
    obj.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    if bevel:
        modifier = obj.modifiers.new("Rounded edges", "BEVEL")
        modifier.width = bevel
        modifier.segments = 2
        bpy.ops.object.modifier_apply(modifier=modifier.name)
    return finish(name, color)


def cylinder(name, location, radius, depth, color, rotation=(0, 0, 0)):
    bpy.ops.mesh.primitive_cylinder_add(
        vertices=12, radius=radius, depth=depth, location=location, rotation=rotation
    )
    return finish(name, color)


def grain_strip(x, y, length, z, phase, color):
    vertices = []
    for index in range(8):
        t = index / 7
        drift = .017 * math.sin(t * 5.1 + phase) + .009 * math.sin(t * 9.5 + phase)
        half_width = .002 + .006 * math.sin(math.pi * t)
        vertices.extend([(x + drift - half_width, y + length * t, z),
                         (x + drift + half_width, y + length * t, z)])
    faces = [(i, i + 1, i + 3, i + 2) for i in range(0, 14, 2)]
    mesh = bpy.data.meshes.new("Grain ribbon")
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("Wood grain", mesh)
    bpy.context.collection.objects.link(obj)
    bpy.context.view_layer.objects.active = obj
    finish("Wood grain", color)


def build():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    pieces = bpy.data.collections.new("Travel hatch")
    scene.collection.children.link(pieces)
    bpy.context.view_layer.active_layer_collection = bpy.context.view_layer.layer_collection.children[pieces.name]
    box("Recessed sill", (0, 0, .06), (2.40, 2.65, .12), (.29, .18, .11), .032)
    frame_color = (.44, .26, .15)
    for x in (-1.09, 1.09):
        box("Side jamb", (x, 0, .129), (.22, 2.62, .17), frame_color, .035)
    for y in (-1.212, 1.212):
        box("End jamb", (0, y, .129), (1.99, .218, .17), frame_color, .035)

    palette = [(.59,.38,.22), (.66,.45,.26), (.61,.41,.235), (.68,.46,.28), (.58,.37,.215)]
    randomizer = random.Random(244)
    for index, tint in enumerate(palette):
        x = (index - 2) * .397
        z = .185 + (.006 if index % 2 else 0)
        box("Oak plank", (x, 0, z - .038), (.382, 2.16, .076), tint, .016)
        for stripe in range(6):
            offset = (stripe - 2.5) * .057
            start = randomizer.uniform(-1.02, -.56)
            length = randomizer.uniform(1.1, .99 - start)
            shade = randomizer.uniform(.74, .92) if stripe % 3 else 1.08
            color = tuple(min(1, channel * shade) for channel in tint)
            grain_strip(x + offset, start, length, z + .0015, index * 1.7 + stripe, color)

    iron = (.235, .252, .24)
    rivet = (.39, .405, .37)
    brass = (.80, .60, .32)
    for x in (-.59, .59):
        box("Hinge strap", (x, -.925, .221), (.16, .64, .06), iron, .022)
        cylinder("Hinge barrel", (x, -1.21, .249), .06, .235, iron, (0, math.pi / 2, 0))
        for y in (-1.045, -.82, -.66):
            cylinder("Hinge rivet", (x, y, .257), .029, .019, rivet)
    for x in (-1.08, 1.08):
        for y in (-1.04, 1.04):
            cylinder("Frame nail", (x, y, .219), .031, .018, iron)
    box("Pull plate", (0, .72, .22), (.43, .28, .055), iron, .026)
    for x in (-.15, .15):
        cylinder("Plate rivet", (x, .75, .256), .028, .018, rivet)
    cylinder("Pull mount", (0, .66, .27), .073, .085, brass)
    bpy.ops.mesh.primitive_torus_add(
        major_segments=20, minor_segments=8, location=(0, .825, .299),
        rotation=(.24, 0, 0), major_radius=.138, minor_radius=.027
    )
    finish("Brass ring pull", brass)

    scratch = bpy.data.collections.new("Mesh export")
    scene.collection.children.link(scratch)
    output = exporter.export_asset(
        {"collection": pieces.name, "file": "travel-hatch.sgmesh", "triangles": 4200,
         "height": .37, "width": 2.65, "center_footprint": True},
        scratch
    )
    bpy.data.collections.remove(scratch)
    print(output)
    return scene


def render(scene, path):
    box("Ground", (0, 0, -.055), (200, 200, .10), (.42, .48, .34), 0)
    bpy.ops.object.camera_add(location=(4.2, 6.4, 7.3))
    camera = bpy.context.object
    camera.rotation_euler = (Vector((0, 0, .11)) - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = 4.37
    scene.camera = camera
    scene.render.engine = "BLENDER_WORKBENCH"
    shade = scene.display.shading
    shade.light = "STUDIO"
    shade.color_type = "OBJECT"
    shade.show_shadows = True
    shade.show_cavity = True
    shade.cavity_type = "BOTH"
    shade.cavity_ridge_factor = .85
    shade.cavity_valley_factor = 1.05
    scene.view_settings.view_transform = "Standard"
    scene.render.resolution_x = 960
    scene.render.resolution_y = 720
    scene.render.resolution_percentage = 100
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--preview")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
    scene = build()
    if args.preview:
        render(scene, args.preview)
