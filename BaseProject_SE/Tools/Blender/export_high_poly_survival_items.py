"""Export game meshes from the approved survival item source."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
helper = Path(__file__).with_name("export_crafting_props.py")
exec(compile(helper.read_text(encoding="utf-8").split("for key,name,ratio in SPECS:")[0],
             str(helper), "exec"))

source = ROOT / "Art/Blender/HighPolySurvivalItems_v01/HighPolySurvivalItems_v01.blend"
OUT = ROOT / "SimpleGame/Assets/Models/Environment_v2"
digest = hashlib.sha256(source.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(source))
for key, filename, ratio in [
    ("HerbalPoultice", "herbal-poultice", .065),
    ("FieldNotebook", "field-notebook", .24),
]:
    collection = bpy.data.collections["Model_" + key]
    bpy.context.scene.collection.children.link(collection)
    bpy.context.view_layer.update()
    export(collection, filename, ratio)
    reports[-1].update(source=source.relative_to(ROOT).as_posix(), source_sha256=digest)
    assert reports[-1]["triangles"] <= 5000
    bpy.context.scene.collection.children.unlink(collection)

(OUT / "survival-items-manifest.json").write_text(json.dumps(reports, indent=2) + "\n",
                                                encoding="utf-8")
print("SURVIVAL_ITEM_EXPORT_OK", flush=True)
