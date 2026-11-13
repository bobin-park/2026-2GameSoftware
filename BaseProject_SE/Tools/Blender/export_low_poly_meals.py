"""Export approved meal collections with the shared crafting mesh exporter."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
helper = Path(__file__).with_name("export_crafting_props.py")
exec(compile(helper.read_text(encoding="utf-8").split("for key,name,ratio in SPECS:")[0],
             str(helper), "exec"))

source = ROOT / "Art/Blender/LowPolyMeals_v02/LowPolyMeals_v02.blend"
OUT = ROOT / "SimpleGame/Assets/Models/Food_v1"
manifest = OUT / "manifest.json"
digest = hashlib.sha256(source.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(source))
specs = {
    "TrailRation": "trail-ration",
    "FruitMeal": "fruit-meal",
    "WarmMeal": "warm-meal",
    "PicnicWrap": "picnic-wrap",
    "CoconutTreat": "coconut-treat",
}
for key, filename in specs.items():
    collection = bpy.data.collections["Model_" + key]
    bpy.context.scene.collection.children.link(collection)
    bpy.context.view_layer.update()
    export(collection, filename, 1)
    reports[-1].update(source=source.relative_to(ROOT).as_posix(), source_sha256=digest)
    bpy.context.scene.collection.children.unlink(collection)

previous = [entry for entry in json.loads(manifest.read_text(encoding="utf-8"))
            if entry["file"] not in {name + ".sgmesh" for name in specs.values()}]
manifest.write_text(json.dumps(previous + reports, indent=2) + "\n", encoding="utf-8")
print("MEAL_EXPORT_OK", flush=True)
