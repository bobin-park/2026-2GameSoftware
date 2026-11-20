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
for name, frame in [("bee-wing-mid", 1), ("bee-windup", 34), ("bee-sting-reach", 38),
                    ("bee-sting", 41), ("bee-recover", 49), ("bee-dead", 1)]:
    original_stinger = None
    scene.frame_set(frame)
    root = bpy.data.objects["Flight root"]
    root.location.y = 0
    if name in ("bee-sting", "bee-sting-reach"):
        abdomen = bpy.data.objects["Abdomen hinge"]
        abdomen.rotation_euler.x = -2.35 if name == "bee-sting" else -1.70
        abdomen.location.z -= .22 if name == "bee-sting" else .13
    if name in ("bee-sting", "bee-sting-reach", "bee-recover"):
        stinger = bpy.data.objects["Tapered stinger"]
        original_stinger = [vertex.co.copy() for vertex in stinger.data.vertices]
        # Slide the tapered ends along the stinger axis while keeping the base seated.
        base = Vector((0, .97, -.22))
        axis = Vector((0, .34, -.21)).normalized()
        reach = {"bee-sting": .40, "bee-sting-reach": .22, "bee-recover": .09}[name]
        for vertex in stinger.data.vertices:
            along = (vertex.co - base).dot(axis)
            amount = max(0, min(1, along / .40))
            vertex.co += axis * (reach * amount)
        stinger.data.update()
    if name == "bee-dead":
        for obj in collection.all_objects:
            if obj.type == "EMPTY" and obj.name.startswith(("Fore wing", "Hind wing")):
                obj.rotation_euler.y *= .25
                obj.rotation_euler.z += .65 if obj.location.x < 0 else -.65
    # The game's forward axis is +Z, corresponding to Blender -Y.
    # The source bee already faces -Y.
    bpy.context.view_layer.update()
    if name == "bee-sting":
        stinger = bpy.data.objects["Tapered stinger"]
        head = bpy.data.objects["Head"]
        assert min((stinger.matrix_world @ Vector(p)).y for p in stinger.bound_box) < min(
            (head.matrix_world @ Vector(p)).y for p in head.bound_box
        ) - .1
    export(collection, name, .22, scale=.58)
    if original_stinger is not None:
        for vertex, position in zip(stinger.data.vertices, original_stinger):
            vertex.co = position
        stinger.data.update()
