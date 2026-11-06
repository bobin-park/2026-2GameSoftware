"""Create independent per-resource authoring files while preserving all existing game/art files."""
import bpy
import hashlib
import json
import math
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
OUT = ROOT / 'Art/Blender/Resources'
SPECS = [
    ('PlantFiber_v01', '식물 섬유', 'Gatherables_v02/Woodland_Gatherables_v02.blend', '01_PlantFiber',
     'Gatherables_v1/plant-fiber.sgmesh'),
    ('Twig_v01', '나뭇가지', 'Gatherables_v01/Woodland_Gatherables_v01.blend', '02_FallenTwig',
     'TreeDrops_v1/twig.sgmesh'),
    ('Clay_v01', '점토', 'Gatherables_v02/Woodland_Gatherables_v02.blend', '03_ClayDeposit',
     'Gatherables_v1/clay.sgmesh'),
    ('Mushroom_v01', '버섯', 'Gatherables_v02/Woodland_Gatherables_v02.blend', '04_MushroomPatch',
     'Gatherables_v1/mushroom.sgmesh'),
    ('Resin_v02', '수지', 'ResinDrop_v02/Woodland_Resin_Drop_v02.blend', 'Resin_Drop_Bowl',
     'TreeDrops_v1/resin.sgmesh'),
]

for key, label, relative, collection_name, runtime in SPECS:
    source = ROOT / 'Art/Blender' / relative
    digest = hashlib.sha256(source.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(source))
    model = bpy.data.collections[collection_name]
    stage = bpy.data.collections['Presentation_NOT_EXPORT']
    kept = set(model.objects) | set(stage.objects)
    for obj in list(bpy.data.objects):
        if obj not in kept or obj.type == 'FONT':
            bpy.data.objects.remove(obj, do_unlink=True)
    for obj in list(model.objects):
        if obj.name.startswith(('Organic earth patch', 'Soft moss')):
            bpy.data.objects.remove(obj, do_unlink=True)
    for collection in list(bpy.data.collections):
        if collection not in {model, stage}:
            bpy.data.collections.remove(collection)
    model.hide_render = model.hide_viewport = False
    points = [obj.matrix_world @ Vector(corner) for obj in model.objects for corner in obj.bound_box]
    low = Vector([min(point[i] for point in points) for i in range(3)])
    high = Vector([max(point[i] for point in points) for i in range(3)])
    shift = Vector((-(low.x + high.x) / 2, -(low.y + high.y) / 2, -low.z))
    for obj in model.objects:
        obj.location += shift
    if 'runtime_center_x' in model:
        model['runtime_center_x'] += shift.x
        model['runtime_center_y'] += shift.y
    scene = bpy.context.scene
    target = Vector((0, 0, (high.z - low.z) / 2))
    scene.camera.location = target + Vector((1, -4, 3))
    scene.camera.rotation_euler = (target - scene.camera.location).to_track_quat('-Z', 'Y').to_euler()
    scene.camera.data.ortho_scale = 2.05 if key != 'Resin_v02' else 1.7
    scene.render.resolution_x = scene.render.resolution_y = 700
    scene.render.resolution_percentage = 100
    scene.cycles.samples = 24
    for obj in stage.objects:
        if obj.type == 'MESH':
            obj.location.z = -.005
    scene['resource_id'] = key
    scene['resource_label'] = label
    scene['scope'] = 'Single-resource authoring copy; current runtime files and gameplay preserved'
    bpy.context.view_layer.update()
    bpy.ops.outliner.orphans_purge(do_recursive=True)
    directory = OUT / key
    directory.mkdir(parents=True, exist_ok=True)
    path = directory / (key + '.blend')
    bpy.ops.wm.save_as_mainfile(filepath=str(path))
    scene.render.filepath = str(directory / 'preview.png')
    bpy.ops.render.render(write_still=True)
    bpy.ops.wm.open_mainfile(filepath=str(path))
    objects = bpy.data.collections[collection_name].objects
    assert objects and all(obj.type in {'MESH', 'CURVE'} for obj in objects)
    assert not any(obj.name.startswith(('Organic earth patch', 'Soft moss')) for obj in objects)
    assert len([c for c in bpy.data.collections if c.name != 'Presentation_NOT_EXPORT']) == 1
    assert hashlib.sha256(source.read_bytes()).hexdigest() == digest
    runtime_path = ROOT / 'SimpleGame/Assets/Models' / runtime
    manifest = dict(resource=key, label=label, collection=collection_name,
                    original_source=str(source.relative_to(ROOT)), original_sha256=digest,
                    runtime=str(runtime_path.relative_to(ROOT)),
                    runtime_sha256=hashlib.sha256(runtime_path.read_bytes()).hexdigest(),
                    source_reopened=True, runtime_changed=False)
    (directory / 'manifest.json').write_text(json.dumps(manifest, indent=2, ensure_ascii=False) + '\n',
                                           encoding='utf-8')
    (directory / 'README.md').write_text(
        '# ' + label + ' 독립 리소스\n\n' +
        '이 폴더는 해당 리소스 한 종류의 Blender 원본과 검토 렌더를 포함한다.\n' +
        'Presentation_NOT_EXPORT는 검토용 배경·조명·카메라다. 기존 묶음 원본은 보존했다.\n' +
        '기존 게임용 메시·아이콘·채집·저장 동작은 변경하지 않았다.\n' +
        'manifest.json에 기존 원본 및 적용 메시의 경로·해시를 기록했다.\n', encoding='utf-8')
    print('SINGLE_RESOURCE_SOURCE_OK', key, flush=True)
