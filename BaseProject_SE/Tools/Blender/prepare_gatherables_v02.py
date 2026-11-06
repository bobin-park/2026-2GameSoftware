"""Remove only the earth/moss bases from three gatherables, preserving the v01 source."""
import bpy
import hashlib
import json
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Art/Blender/Gatherables_v01/Woodland_Gatherables_v01.blend'
OUT = ROOT / 'Art/Blender/Gatherables_v02'
(OUT / 'Renders').mkdir(parents=True, exist_ok=True)
digest = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
specs = [('01_PlantFiber', '식물 섬유', -2.05), ('03_ClayDeposit', '점토', 0),
         ('04_MushroomPatch', '버섯', 2.05)]
report = []
for name, label, target_x in specs:
    collection = bpy.data.collections[name]
    full = []
    retained = []
    removed = []
    for obj in list(collection.objects):
        is_base = obj.name.startswith(('Organic earth patch', 'Soft moss'))
        evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh = evaluated.to_mesh()
        points = [evaluated.matrix_world @ vertex.co for vertex in mesh.vertices]
        if not ('central vein' in obj.name or obj.name.startswith('Radial underside gill')):
            full.extend(points)
        if is_base:
            removed.append(obj.name)
        else:
            retained.extend(points)
        evaluated.to_mesh_clear()
        if is_base:
            bpy.data.objects.remove(obj, do_unlink=True)
    low = Vector([min(p[i] for p in full) for i in range(3)])
    high = Vector([max(p[i] for p in full) for i in range(3)])
    center_x = (low.x + high.x) / 2
    center_y = (low.y + high.y) / 2
    foot = min(p.z for p in retained)
    shift = target_x - center_x
    for obj in collection.objects:
        obj.location.x += shift
        obj.location.z -= foot
    # Removing a presentation base must not enlarge the actual resource in game.
    collection['runtime_scale'] = .95 / max(high.x - low.x, high.y - low.y, high.z - low.z)
    collection['runtime_center_x'] = target_x
    collection['runtime_center_y'] = center_y
    assert not any(obj.name.startswith(('Organic earth patch', 'Soft moss')) for obj in collection.objects)
    report.append(dict(collection=name, removed=removed, runtime_scale=collection['runtime_scale']))

scene = bpy.context.scene
for collection in bpy.data.collections:
    if collection.name != 'Presentation_NOT_EXPORT':
        collection.hide_render = collection.name not in [spec[0] for spec in specs]
        collection.hide_viewport = collection.hide_render
for obj in bpy.data.collections['Presentation_NOT_EXPORT'].objects:
    if obj.type == 'FONT':
        match = next((spec for spec in specs if obj.data.body == spec[1]), None)
        obj.hide_render = match is None
        if match:
            obj.location.x = match[2]
    if obj.name == 'Review stage only':
        obj.location.z = -.005
target = Vector((0, 0, .45))
scene.camera.location = target + Vector((0, -9, 7))
scene.camera.rotation_euler = (target - scene.camera.location).to_track_quat('-Z', 'Y').to_euler()
scene.camera.data.ortho_scale = 7.3
scene.render.resolution_x = 1500
scene.render.resolution_y = 650
scene['scope'] = 'Gatherable bodies only; earth and moss bases removed; original v01 preserved'
bpy.context.view_layer.update()
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / 'Woodland_Gatherables_v02.blend'))
scene.render.filepath = str(OUT / 'Renders/01_no_bases.png')
bpy.ops.render.render(write_still=True)
assert hashlib.sha256(SOURCE.read_bytes()).hexdigest() == digest
(OUT / 'manifest.json').write_text(json.dumps(dict(source_sha256=digest, assets=report), indent=2,
                                               ensure_ascii=False) + '\n', encoding='utf-8')
print('GATHERABLE_BASES_REMOVED_OK', report, flush=True)
