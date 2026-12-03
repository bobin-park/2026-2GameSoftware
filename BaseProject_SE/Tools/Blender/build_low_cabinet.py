"""Author and export the low cabinet in game world units."""
import sys
from pathlib import Path

import bpy

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_environment_meshes as exporter


def piece(collection, name, center, size, pigment, bevel):
    bpy.ops.mesh.primitive_cube_add(size=1, location=center)
    obj = bpy.context.object
    obj.name = name
    for owner in list(obj.users_collection):
        owner.objects.unlink(obj)
    collection.objects.link(obj)
    obj.dimensions = size
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    bevel_modifier = obj.modifiers.new("Rounded woodworking edges", "BEVEL")
    bevel_modifier.width = bevel
    bevel_modifier.segments = 3
    color = obj.data.color_attributes.new(name="Color", type="FLOAT_COLOR", domain="POINT")
    for vertex in color.data:
        vertex.color_srgb = (*pigment, 1)
    obj.data.attributes.new(name="sway_weight", type="FLOAT", domain="POINT")


bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
cabinet = bpy.data.collections.new("Low Cabinet")
scratch = bpy.data.collections.new("Export Scratch")
scene.collection.children.link(cabinet)
scene.collection.children.link(scratch)

walnut = (.43, .25, .13)
oak = (.58, .37, .20)
edge = (.67, .46, .26)
brass = (.77, .57, .27)
pieces = [
    ("Carcass", (0, .01, .345), (1.43, .63, .46), walnut, .028),
    ("Lower rail", (0, 0, .145), (1.46, .65, .12), walnut, .024),
    ("Top edge", (0, 0, .61), (1.56, .73, .08), edge, .025),
    ("Top plank front", (0, -.11, .651), (1.50, .26, .04), (.71, .48, .27), .012),
    ("Top plank rear", (0, .145, .651), (1.50, .245, .04), (.65, .42, .22), .012),
    ("Upper drawer", (0, -.322, .509), (1.32, .06, .115), oak, .014),
    ("Drawer pull", (0, -.362, .511), (.172, .042, .031), brass, .012),
]
for side in (-1, 1):
    for depth in (-1, 1):
        pieces.append(("Foot", (side * .628, depth * .226, .062), (.146, .144, .124), walnut, .023))
    pieces.extend((
        ("Door", (side * .334, -.323, .314), (.647, .058, .255), oak, .021),
        ("Raised door panel", (side * .334, -.355, .314), (.494, .026, .165), edge, .023),
        ("Door pull", (side * .105, -.379, .336), (.061, .041, .063), brass, .016),
    ))
for name, center, size, pigment, bevel in pieces:
    piece(cabinet, name, center, size, pigment, bevel)

exporter.OUTPUT = exporter.ROOT / "SimpleGame/Assets/Models/Environment_v2"
result = exporter.export_asset(
    {"collection": cabinet.name, "file": "decor-low-cabinet.sgmesh", "triangles": 2200,
     "height": .671, "width": 1.56, "center_footprint": True}, scratch)
print(result, flush=True)
