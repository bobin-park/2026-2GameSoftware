"""Review exported runtime face PNGs on the approved head; not an engine screenshot."""
import bpy,json
from pathlib import Path
from mathutils import Vector

ROOT=Path(__file__).resolve().parents[2]
ASSET=ROOT/'SimpleGame/Assets/Models/Monkey_v1'
OUT=ROOT/'Art/Blender/MonkeyFaceRuntime_v01'
OUT.mkdir(parents=True,exist_ok=True)
SOURCE=ROOT/json.loads((ASSET/'manifest.json').read_text(encoding='utf-8'))['source']
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
scene=bpy.context.scene
rig=bpy.data.objects['Monkey_Rig_v06']
manifest=json.loads((SOURCE.parent/'manifest.json').read_text(encoding='utf-8'))
clip=next(c for c in manifest['clips'] if c['name']=='Idle')
action=bpy.data.actions[clip['action']]
rig.animation_data.action=action
rig.animation_data.action_slot=action.slots[0]
scene.frame_set(1)
head=bpy.data.objects['Simple rounded A head']
mat=bpy.data.materials.new('Runtime face PNG review')
mat.use_nodes=True
head.data.materials[0]=mat
texture=mat.node_tree.nodes.new('ShaderNodeTexImage')
bsdf=mat.node_tree.nodes.get('Principled BSDF')
bsdf.inputs['Roughness'].default_value=.85
mat.node_tree.links.new(texture.outputs['Color'],bsdf.inputs['Base Color'])
scene.cycles.samples=12
scene.render.resolution_x=scene.render.resolution_y=640
scene.render.resolution_percentage=100
scene.camera.location=(1.5,-6,2.4)
scene.camera.rotation_euler=(Vector((0,-.02,1.55))-scene.camera.location).to_track_quat('-Z','Y').to_euler()
scene.camera.data.ortho_scale=1.8
for state in ('neutral','blink','happy','happy-blink','hit','death'):
    path=ASSET/('color-2.png' if state=='neutral' else 'face-'+state+'.png')
    texture.image=bpy.data.images.load(str(path),check_existing=False)
    scene.render.filepath=str(OUT/(state+'.png'))
    bpy.ops.render.render(write_still=True)
print('EXPORTED_FACE_REVIEW_OK',flush=True)
