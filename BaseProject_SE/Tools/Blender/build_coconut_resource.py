"""Create and export the shared coconut fruit model."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as props

helper = Path(__file__).with_name("export_crafting_props.py")
exec(compile(helper.read_text(encoding="utf-8").split("for key,name,ratio in SPECS:")[0],
             str(helper), "exec"))

props.start("Coconut")
OUT = ROOT / "SimpleGame/Assets/Models/Food_v1"
husk = props.material("Fibrous chestnut husk", (.23, .105, .035), weave=True)
seam = props.material("Dry husk fibres", (.31, .159, .058))
eye = props.material("Dark germination pores", (.073, .031, .012))
shell = props.ell("Rounded coconut husk", (0, 0, .44), (.34, .31, .44), husk)
for vertex in shell.data.vertices:
    p = vertex.co
    angle = math.atan2(p.y, p.x)
    swell = 1 + .04 * math.cos(angle * 3 + p.z) - .08 * p.z
    p.x *= swell
    p.y *= swell

for i in range(12):
    points = []
    for j in range(15):
        t = .25 + j * .175
        angle = i * math.tau / 12 + .13 * math.sin(t * 2 + i)
        swell = 1 + .04 * math.cos(angle * 3 + math.cos(t)) - .08 * math.cos(t)
        points.append((.343 * swell * math.sin(t) * math.cos(angle),
                       .313 * swell * math.sin(t) * math.sin(angle),
                       .44 + .44 * math.cos(t)))
    props.tube("Longitudinal husk fibre", points, .004, seam, 5)
for x, y, z in [(-.084, -.058, .853), (.083, -.047, .853), (0, .084, .857)]:
    props.ell("Recessed pore", (x, y, z), (.034, .031, .012), eye)

folder = ROOT / "Art/Blender/Resources/Coconut_v01"
folder.mkdir(parents=True, exist_ok=True)
props.setup_stage()
scene = bpy.context.scene
scene.camera.location = (1.35, -3, 2.1)
target = Vector((0, 0, .44))
scene.camera.rotation_euler = (target - scene.camera.location).to_track_quat("-Z", "Y").to_euler()
scene.camera.data.ortho_scale = 1.45
scene.render.resolution_x = scene.render.resolution_y = 600
scene.cycles.samples = 20
scene.render.filepath = "//preview.png"
source = folder / "Coconut_v01.blend"
bpy.ops.wm.save_as_mainfile(filepath=str(source))
export(props.model, "coconut", .55, scale=.66)
manifest = OUT / "manifest.json"
entries = [entry for entry in json.loads(manifest.read_text(encoding="utf-8"))
           if entry["file"] != "coconut.sgmesh"]
reports[-1].update(source=source.relative_to(ROOT).as_posix(),
                   source_sha256=hashlib.sha256(source.read_bytes()).hexdigest())
manifest.write_text(json.dumps(entries + reports, indent=2) + "\n", encoding="utf-8")
bpy.ops.render.render(write_still=True)
