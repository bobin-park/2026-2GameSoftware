"""Review approved coat in monkey rest space; never overwrite either source."""
import bpy
import math
import sys
from pathlib import Path
from mathutils import Vector
sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as r
import winter_prop_fit

root = r.ROOT
bpy.ops.wm.open_mainfile(filepath=str(root / 'Art/Blender/Monkey3D_Animation_v08/Woodland_Monkey_Animation_v08.blend'))
rig = bpy.data.objects['Monkey_Rig_v06']
rig.animation_data.action = None
rig.data.pose_position = 'REST'
for obj in bpy.data.objects:
    obj.hide_render = not (obj.type == 'MESH' and any(m.type == 'ARMATURE' and m.object == rig for m in obj.modifiers))
source = root / 'Art/Blender/Resources/WinterCoat_v01/WinterCoat_v01.blend'
with bpy.data.libraries.load(str(source), link=False) as (src, dst):
    dst.collections = ['Model_WinterCoat_v01']
collection = dst.collections[0]
bpy.context.scene.collection.children.link(collection)
for obj in list(collection.objects):
    evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
    mesh = bpy.data.meshes.new_from_object(evaluated)
    for vertex in mesh.vertices:
        p = obj.matrix_world @ vertex.co
        sleeve = any(word in obj.name.lower() for word in ['sleeve', 'cuff'])
        vertex.co = winter_prop_fit.fit(p, sleeve)
    mesh.update()
    fitted = bpy.data.objects.new('Winter fitted ' + obj.name, mesh)
    collection.objects.link(fitted)
    obj.hide_render = True
r.stage = bpy.data.collections.new('Winter fitting studio NOT EXPORT')
bpy.context.scene.collection.children.link(r.stage)
r.setup_stage()
scene = bpy.context.scene
scene.render.engine = 'CYCLES'
scene.cycles.samples = 20
scene.cycles.use_denoising = True
scene.render.resolution_x = scene.render.resolution_y = 800
scene.render.resolution_percentage = 100
scene.view_settings.view_transform = 'AgX'
scene.render.film_transparent = False
scene.camera.data.ortho_scale = 2.8
target = Vector((0, 0, 1.0))
out = root / 'Art/Blender/Winter_Review_v01'
out.mkdir(parents=True, exist_ok=True)
for name, offset in [('front', (1.8, -5, 2.5)), ('rear', (-1.8, 5, 2.5))]:
    scene.camera.location = target + Vector(offset)
    scene.camera.rotation_euler = (target - scene.camera.location).to_track_quat('-Z', 'Y').to_euler()
    scene.render.filepath = str(out / ('winter-coat-worn-' + name + '.png'))
    bpy.ops.render.render(write_still=True)
print('WINTER_WEAR_FIT_OK', flush=True)
