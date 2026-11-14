"""Bake the woodland bee's keyed poses into shared runtime meshes."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
helper = Path(__file__).with_name("export_crafting_props.py")
exec(compile(helper.read_text(encoding="utf-8").split("for key,name,ratio in SPECS:")[0],
             str(helper), "exec"))

source = ROOT / "Art/Blender/WoodlandBee_v01/WoodlandBee_v01.blend"
OUT = ROOT / "SimpleGame/Assets/Models/Environment_v2"
bpy.ops.wm.open_mainfile(filepath=str(source))
scene = bpy.context.scene
collection = bpy.data.collections["Model_WoodlandBee_v01"]
for name, frame in [("bee-wing-up", 2), ("bee-wing-down", 4), ("bee-sting", 41)]:
    scene.frame_set(frame)
    root = bpy.data.objects["Flight root"]
    root.location.y = 0
    # The game's forward axis is +Z, corresponding to Blender -Y.
    # The source bee already faces -Y.
    bpy.context.view_layer.update()
    export(collection, name, .22, scale=.58)
