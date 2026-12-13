"""Build the wooden dining chair and export its shared world mesh."""
import sys
from pathlib import Path

import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_dining_tables import box, exporter


bpy.ops.wm.read_factory_settings(use_empty=True)
root = bpy.context.scene.collection
chair = bpy.data.collections.new("Wooden Dining Chair")
scratch = bpy.data.collections.new("Export Scratch")
root.children.link(chair)
root.children.link(scratch)

oak = (.62, .39, .22)
frame = (.47, .28, .145)
edge = (.66, .44, .26)
for side in (-1, 1):
    x = side * .277
    box(chair, "Rear post", (x, .286, .483), (.102, .096, .966), frame, .014, True)
    box(chair, "Front leg", (x, -.269, .233), (.108, .106, .466), frame, .015, True)
    box(chair, "Side apron", (x, 0, .416), (.086, .580, .092), frame, .013)
    box(chair, "Side stretcher", (x, 0, .217), (.052, .517, .060), frame, .012)
for y in (-.267, .267):
    box(chair, "Seat rail", (0, y, .417), (.551, .071, .085), frame, .014)
for index in range(4):
    y = (index - 1.5) * .163
    tone = tuple(channel - .012 * (index % 2) for channel in oak)
    box(chair, "Rounded seat plank", (0, y, .477), (.704, .161, .087), tone, .016)
for height, width, thickness in ((.632, .514, .053), (.77, .530, .068), (.938, .663, .118)):
    box(chair, "Curved-edge ladder back", (0, .285, height), (width, .067, thickness), edge, .022)
for x in (-.233, .233):
    box(chair, "Exposed wooden peg", (x, .245, .934), (.035, .012, .035), (.38, .226, .124), .007)

exporter.OUTPUT = exporter.ROOT / "SimpleGame/Assets/Models/Environment_v2"
result = exporter.export_asset(
    {"collection": chair.name, "file": "decor-wooden-chair.sgmesh", "triangles": 2000,
     "height": 1.02, "width": .72, "center_footprint": True}, scratch)
print(result, flush=True)
