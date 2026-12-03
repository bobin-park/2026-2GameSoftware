"""Build matching one- and two-seat sofas and export both game meshes."""
import sys
from pathlib import Path

import bpy

sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))
from build_dining_tables import box, exporter


def build(collection, seats):
    width = .98 + .74 * (seats - 1)
    wood = (.45, .28, .16)
    inset = (.28, .39, .30)
    fabric = (.43, .55, .42)
    piping = (.57, .65, .49)

    for x in (-width * .5 + .11, width * .5 - .11):
        for y in (-.29, .29):
            box(collection, "Tapered walnut foot", (x, y, .068), (.113, .122, .136),
                wood, .020, taper=True, segments=3)
    box(collection, "Walnut plinth", (0, 0, .161), (width, .812, .105), wood, .041, segments=3)
    box(collection, "Upholstered base", (0, 0, .247), (width - .028, .792, .153),
        inset, .056, segments=4)
    box(collection, "Padded back frame", (0, .312, .517), (width - .024, .187, .607),
        inset, .080, segments=4)

    for side in (-1, 1):
        x = side * (width * .5 - .091)
        box(collection, "Rolled arm", (x, -.007, .415), (.174, .751, .320),
            fabric, .077, segments=4)
        box(collection, "Front arm seam", (x, -.347, .421), (.120, .070, .233),
            piping, .033, segments=3)

    pitch = (width - .31) / seats
    for index in range(seats):
        x = pitch * (index - (seats - 1) * .5)
        box(collection, "Seat piping", (x, -.042, .336), (pitch - .018, .652, .090),
            piping, .041, segments=3)
        box(collection, "Seat cushion", (x, -.042, .389), (pitch - .023, .649, .155),
            fabric, .073, segments=4)
        box(collection, "Back cushion seam", (x, .242, .620), (pitch - .025, .117, .348),
            piping, .052, segments=3)
        box(collection, "Back cushion", (x, .197, .620), (pitch - .029, .154, .354),
            fabric, .072, segments=4)
    return width


def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    root = bpy.context.scene.collection
    scratch = bpy.data.collections.new("Export Scratch")
    root.children.link(scratch)
    exporter.OUTPUT = exporter.ROOT / "SimpleGame/Assets/Models/Environment_v2"
    for seats, name in ((1, "single"), (2, "double")):
        collection = bpy.data.collections.new(f"{seats}-Seat Sofa")
        root.children.link(collection)
        width = build(collection, seats)
        result = exporter.export_asset(
            {"collection": collection.name, "file": f"decor-{name}-sofa.sgmesh",
             "triangles": 3800, "height": .83, "width": width, "center_footprint": True}, scratch)
        print(result, flush=True)


if __name__ == "__main__":
    main()
