"""Export approved winter resources without modifying either Blender source."""
from pathlib import Path
import sys
import bmesh
sys.path.insert(0, str(Path(__file__).resolve().parent))
import winter_prop_fit

helper = Path(__file__).with_name('export_crafting_props.py')
exec(compile(helper.read_text(encoding='utf-8').split('for key,name,ratio in SPECS:')[0],
             str(helper), 'exec'))
OUT = ROOT / 'SimpleGame/Assets/Models/Winter_v1'
OUT.mkdir(parents=True, exist_ok=True)
reports.clear()
anchors.clear()
wearable_only = '--wearable-only' in sys.argv
if wearable_only:
    reports.extend(entry for entry in json.loads((OUT / 'manifest.json').read_text())['meshes']
                   if not entry['file'].startswith('coat-'))


for key, name, ratio in [('WinterFur_v01', 'winter-fur', .24),
                         ('WinterCoat_v01', 'winter-coat', .32)]:
    if wearable_only and name == 'winter-fur':
        continue
    source = ROOT / 'Art/Blender/Resources' / key / (key + '.blend')
    digest = hashlib.sha256(source.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(source))
    col = bpy.data.collections['Model_' + key]
    if name == 'winter-fur':
        bpy.ops.object.select_all(action='DESELECT')
        for obj in col.objects:
            obj.select_set(True)
        bpy.context.view_layer.objects.active = next(iter(col.objects))
        bpy.ops.object.join()
    before = len(reports)
    if not wearable_only:
        export(col, name, ratio)
    if name == 'winter-coat':
        parts = {}
        for obj in col.objects:
            evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
            mesh = evaluated.to_mesh()
            sleeve = any(word in obj.name.lower() for word in ['sleeve', 'cuff'])
            positions = [winter_prop_fit.fit(obj.matrix_world @ v.co, sleeve) for v in mesh.vertices]
            for face in mesh.polygons:
                centre = sum((positions[i] for i in face.vertices), Vector()) / len(face.vertices)
                part = ('coat-' + ('upper-' if centre.z > .83 else 'fore-') +
                        ('l' if centre.x > 0 else 'r')) if sleeve else 'coat-body'
                entry = parts.setdefault(part, ([], [], []))
                first = len(entry[0])
                entry[0].extend(positions[i] for i in face.vertices)
                entry[1].append(tuple(range(first, first + len(face.vertices))))
                entry[2].append(mesh.materials[face.material_index])
            evaluated.to_mesh_clear()
        for part, (vertices, faces, materials) in parts.items():
            data = bpy.data.meshes.new(part)
            data.from_pydata(vertices, [], faces)
            unique = list(dict.fromkeys(materials))
            for material in unique:
                data.materials.append(material)
            for face, material in zip(data.polygons, materials):
                face.material_index = unique.index(material)
                face.use_smooth = True
            # The split export duplicates corners. Weld them before decimation so it
            # simplifies a connected surface instead of dropping isolated faces.
            topology = bmesh.new()
            topology.from_mesh(data)
            bmesh.ops.remove_doubles(topology, verts=list(topology.verts), dist=0.00001)
            topology.to_mesh(data)
            topology.free()
            data.update()
            obj = bpy.data.objects.new(part, data)
            collection = bpy.data.collections.new('Export_' + part)
            bpy.context.scene.collection.children.link(collection)
            collection.objects.link(obj)
            export(collection, part, ratio, fitted='winter')
            obj.hide_render = True
    for report in reports[before:]:
        report['source'] = str(source.relative_to(ROOT))
        report['source_sha256'] = digest
    if wearable_only:
        continue
    for obj in bpy.data.collections['Presentation_NOT_EXPORT'].objects:
        if obj.type in {'MESH', 'FONT'}:
            obj.hide_render = True
    scene = bpy.context.scene
    scene.render.resolution_x = scene.render.resolution_y = 256
    scene.render.resolution_percentage = 100
    scene.cycles.samples = 24
    scene.render.film_transparent = True
    scene.render.filepath = str(ICONS / (name + '-v1.png'))
    bpy.ops.render.render(write_still=True)
    assert hashlib.sha256(source.read_bytes()).hexdigest() == digest
    print('WINTER_EXPORT_OK', name, flush=True)

# Keep approved v1 intact; v2 retains its five cells and adds fur and coat.
if not wearable_only:
    base = bpy.data.images.load(str(ICONS / 'crafting-props-v1.png'), check_existing=False)
    pixels = [np.array(base.pixels[:], dtype=np.float32).reshape(256, 1280, 4)]
    for name in ['winter-fur', 'winter-coat']:
        image = bpy.data.images.load(str(ICONS / (name + '-v1.png')), check_existing=False)
        pixels.append(np.array(image.pixels[:], dtype=np.float32).reshape(256, 256, 4))
    atlas = bpy.data.images.new('Crafting and winter item atlas', width=1792, height=256, alpha=True)
    atlas.pixels.foreach_set(np.concatenate(pixels, axis=1).ravel())
    atlas.filepath_raw = str(ICONS / 'crafting-props-v2.png')
    atlas.file_format = 'PNG'
    atlas.save()
(OUT / 'manifest.json').write_text(json.dumps(dict(meshes=reports, anchors=anchors), indent=2) + '\n')
header = '// Generated by export_winter_resources.py\n#pragma once\nnamespace tutorial { namespace winter_props {\n'
for name, floor in anchors.items():
    header += 'constexpr float ' + ''.join(word.title() for word in name.split('-')) + 'Floor = ' + format(floor, '.9f') + 'f;\n'
header += '} }\n'
(ROOT / 'SimpleGame/WinterPropAnchors.h').write_text(header)
print('WINTER_RESOURCES_COMPLETE', flush=True)
