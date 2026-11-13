"""Export game meshes from the approved facility review source."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
helper = Path(__file__).with_name("export_crafting_props.py")
exec(compile(helper.read_text(encoding="utf-8").split("for key,name,ratio in SPECS:")[0],
             str(helper), "exec"))

source = ROOT / "Art/Blender/HighPolyFacilities_v01/HighPolyFacilities_v01.blend"
OUT = ROOT / "SimpleGame/Assets/Models/Environment_v2"
digest = hashlib.sha256(source.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(source))
for key, filename, ratio in [
    ("CookingStation", "cooking-station", .24),
    ("StorageChest", "storage-chest", .22),
    ("GardenBed", "garden-bed", .14),
]:
    collection = bpy.data.collections["Model_" + key]
    bpy.context.scene.collection.children.link(collection)
    bpy.context.view_layer.update()
    export(collection, filename, ratio)
    reports[-1].update(source=source.relative_to(ROOT).as_posix(), source_sha256=digest)
    assert reports[-1]["triangles"] <= 5000
    bpy.context.scene.collection.children.unlink(collection)

(OUT / "facility-manifest.json").write_text(json.dumps(reports, indent=2) + "\n", encoding="utf-8")
print("FACILITY_EXPORT_OK", flush=True)
