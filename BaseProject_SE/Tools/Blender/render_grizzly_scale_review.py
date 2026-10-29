"""Render a game-angle study and proposed scale alongside the approved monkey."""
import bpy,json,hashlib
from pathlib import Path
from mathutils import Vector

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'Art/Blender/Grizzly3D_v01'
SOURCE=OUT/'Woodland_Grizzly_3D_v01.blend'
before=hashlib.sha256(SOURCE.read_bytes()).hexdigest()
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
scene=bpy.context.scene
camera=scene.camera
target=Vector((0,-.15,1.3))
camera.location=target+Vector((7,-7,7))
camera.rotation_euler=(target-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.ortho_scale=7.2
scene.render.filepath=str(OUT/'Renders/game-quarter.png')
bpy.ops.render.render(write_still=True)
manifest=json.loads((ROOT/'SimpleGame/Assets/Models/Monkey_v1/manifest.json').read_text(encoding='utf-8'))
monkey=ROOT/manifest['source']
with bpy.data.libraries.load(str(monkey),link=False) as (source,destination):
    destination.objects=['Monkey_Rig_v06']+[spec['object'] for spec in manifest['materials']]
    destination.actions=['Monkey_Anim_v06_Idle']
collection=bpy.data.collections.new('Monkey_scale_review_NOT_EXPORT')
scene.collection.children.link(collection)
for obj in destination.objects:
    collection.objects.link(obj)
bpy.context.view_layer.update()
rig=bpy.data.objects['Monkey_Rig_v06']
rig.animation_data.action=bpy.data.actions['Monkey_Anim_v06_Idle']
rig.animation_data.action_slot=rig.animation_data.action.slots[0]
scene.frame_set(1)
holder=bpy.data.objects.new('Proposed relative scale NOT EXPORT',None)
collection.objects.link(holder)
for obj in destination.objects:
    if obj.parent is None:
        obj.parent=holder
holder.scale=(1.4/1.8,)*3
holder.location=(-2.75,-.65,0)
bpy.context.view_layer.update()
target=Vector((-.9,-.1,1.1))
camera.location=target+Vector((8,-8,8))
camera.rotation_euler=(target-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.ortho_scale=8.4
scene.render.filepath=str(OUT/'Renders/player-scale-comparison.png')
bpy.ops.render.render(write_still=True)
assert hashlib.sha256(SOURCE.read_bytes()).hexdigest()==before
print('GRIZZLY_SCALE_REVIEW_OK source unchanged; proposed scale only',flush=True)
