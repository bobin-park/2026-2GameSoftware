"""Export the approved freshwater snail as a shared game mesh."""
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
helper = Path(__file__).with_name("export_crafting_props.py")
exec(compile(helper.read_text(encoding="utf-8").split("for key,name,ratio in SPECS:")[0],
             str(helper), "exec"))

source = ROOT / "Art/Blender/Resources/FreshwaterSnail_v01/FreshwaterSnail_v01.blend"
OUT = ROOT / "SimpleGame/Assets/Models/Food_v1"
bpy.ops.wm.open_mainfile(filepath=str(source))
export(bpy.data.collections["Model_FreshwaterSnail_v01"], "freshwater-snail", .28, scale=.30)
manifest = OUT / "manifest.json"
entries = [entry for entry in json.loads(manifest.read_text(encoding="utf-8"))
           if entry["file"] != "freshwater-snail.sgmesh"]
reports[-1].update(source=source.relative_to(ROOT).as_posix(),
                   source_sha256=hashlib.sha256(source.read_bytes()).hexdigest())
manifest.write_text(json.dumps(entries + reports, indent=2) + "\n", encoding="utf-8")
