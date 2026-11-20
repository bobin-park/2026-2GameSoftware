"""Bake the woodland bee's keyed poses into shared runtime meshes."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
helper = Path(__file__).with_name("export_crafting_props.py")
exec(compile(helper.read_text(encoding="utf-8").split("for key,name,ratio in SPECS:")[0],
             str(helper), "exec"))

source = ROOT / "Art/Blender/WoodlandBee_v01/WoodlandBee_v01.blend"
OUT = ROOT / "SimpleGame/Assets/Models/Environment_v2"
if source.exists():
    bpy.ops.wm.open_mainfile(filepath=str(source))
else:
    builder = Path(__file__).with_name("build_woodland_bee.py")
    model_code = builder.read_text(encoding="utf-8").split("folder = p.ROOT")[0]
    exec(compile(model_code, str(builder), "exec"), {"__file__": str(builder)})
scene = bpy.context.scene
collection = bpy.data.collections["Model_WoodlandBee_v01"]
for name, frame in [("bee-windup", 34), ("bee-recover", 49), ("bee-dead", 1)]:
    scene.frame_set(frame)
    root = bpy.data.objects["Flight root"]
    root.location.y = 0
    if name == "bee-dead":
        for obj in collection.all_objects:
            if obj.type == "EMPTY" and obj.name.startswith(("Fore wing", "Hind wing")):
                obj.rotation_euler.y *= .25
                obj.rotation_euler.z += .65 if obj.location.x < 0 else -.65
    # The game's forward axis is +Z, corresponding to Blender -Y.
    # The source bee already faces -Y.
    bpy.context.view_layer.update()
    export(collection, name, .22, scale=.58)
