"""Build and export the three dining tables with baked surface colors."""
import math
import sys
from pathlib import Path

import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_environment_meshes as exporter


def decorate(obj, pigment):
    color = obj.data.color_attributes.new(name="Color", type="FLOAT_COLOR", domain="POINT")
    for vertex, sample in zip(obj.data.vertices, color.data):
        sample.color_srgb = (*pigment(vertex.co), 1)
    obj.data.attributes.new(name="sway_weight", type="FLOAT", domain="POINT")


def box(collection, name, center, size, pigment, bevel, taper=False, segments=2):
    bpy.ops.mesh.primitive_cube_add(size=1, location=center)
    obj = bpy.context.object
    obj.name = name
    collection.objects.link(obj)
    for owner in list(obj.users_collection):
        if owner != collection:
            owner.objects.unlink(obj)
    for vertex in obj.data.vertices:
        for axis in range(3):
            vertex.co[axis] *= size[axis]
        if taper and vertex.co.z < 0:
            vertex.co.x *= .63
            vertex.co.y *= .63
    modifier = obj.modifiers.new("Rounded edges", "BEVEL")
    modifier.width = bevel
    modifier.segments = segments
    decorate(obj, lambda _: pigment)


def tabletop_surface(collection, name, half_size, height, nx, ny, pigment):
    points = [((2 * x / nx - 1) * half_size[0], (2 * y / ny - 1) * half_size[1], height)
              for y in range(ny + 1) for x in range(nx + 1)]
    faces = [(y * (nx + 1) + x, y * (nx + 1) + x + 1,
              (y + 1) * (nx + 1) + x + 1, (y + 1) * (nx + 1) + x)
             for y in range(ny) for x in range(nx)]
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    decorate(obj, pigment)


def marble(vertex):
    x, y = vertex.xy
    sweep = x + .71 * y + .13 * math.sin(5 * y + x) + .027 * math.sin(28 * y + 7 * x)
    vein_offset = (sweep + .16) % .49 - .245
    vein = math.exp(-abs(vein_offset) * 36)
    cloud = .018 * math.sin(13 * x - 17 * y)
    return (.92 - .22 * vein + cloud, .904 - .19 * vein + cloud, .865 - .145 * vein + cloud)


def walnut(vertex):
    x, y = vertex.xy
    plank = math.floor((y + .60) / .24)
    line = y * 134 + 1.9 * math.sin(5 * x + y * 9) + .7 * math.sin(18 * x)
    grain = (.018 * math.cos(line) + .025 * math.sin(4 * x + 29 * y) + .018 * (plank % 3 - 1))
    return (.62 + grain, .39 + grain, .22 + grain * .62)


def build(collection, style):
    frame = {"wood": (.47, .28, .145), "marble": (.36, .25, .19), "pearl": (.35, .215, .145)}[style]
    for x in (-.738, .738):
        for y in (-.412, .412):
            box(collection, "Tapered leg", (x, y, .409), (.155, .155, .818), frame, .020, True)
    for y in (-.441, .441):
        box(collection, "Long apron", (0, y, .746), (1.62, .081, .137), frame, .016)
    for x in (-.738, .738):
        box(collection, "Side apron", (x, 0, .746), (.094, .85, .137), frame, .016)

    if style == "wood":
        for row in range(5):
            y = (row - 2) * .233
            tone = (.64 - .013 * (row % 3), .415 - .018 * (row % 3), .234 - .012 * (row % 3))
            box(collection, "Joined plank", (0, y, .863), (1.90, .231, .11), tone, .016)
        tabletop_surface(collection, "Baked longitudinal grain", (.934, .557), .919, 28, 35, walnut)
    elif style == "marble":
        box(collection, "Beveled ivory stone slab", (0, 0, .859), (1.90, 1.17, .118),
            (.885, .859, .809), .028)
        tabletop_surface(collection, "Baked marble veins", (.922, .556), .919, 54, 34, marble)
    else:
        box(collection, "Walnut tray", (0, 0, .856), (1.90, 1.17, .096), frame, .025)
        for y in (-.521, .521):
            box(collection, "Long inlay border", (0, y, .912), (1.80, .053, .020), (.61, .42, .24), .008)
        for x in (-.872, .872):
            box(collection, "Side inlay border", (x, 0, .912), (.042, 1.00, .020), (.61, .42, .24), .008)
        palette = [(.83, .88, .86), (.76, .87, .88), (.91, .87, .78), (.84, .84, .93), (.72, .83, .81)]
        for y in range(5):
            for x in range(9):
                tone = palette[(x * 11 + y * 7 + x * y * 2) % len(palette)]
                box(collection, "Mother-of-pearl tessera", ((x - 4) * .188, (y - 2) * .194, .907),
                    (.183, .189, .025), tone, .012)


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    root = bpy.context.scene.collection
    scratch = bpy.data.collections.new("Export Scratch")
    root.children.link(scratch)
    exporter.OUTPUT = exporter.ROOT / "SimpleGame/Assets/Models/Environment_v2"
    for style in ("wood", "marble", "pearl"):
        collection = bpy.data.collections.new(style.title() + " Dining Table")
        root.children.link(collection)
        build(collection, style)
        result = exporter.export_asset(
            {"collection": collection.name, "file": f"decor-{style}-dining-table.sgmesh",
             "triangles": 4600, "height": .925, "width": 1.90, "center_footprint": True}, scratch)
        print(result, flush=True)


if __name__ == "__main__":
    main()
