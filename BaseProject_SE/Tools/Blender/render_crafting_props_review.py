"""Render a comparison from five independent native sources; do not save a combined model."""
import bpy
import math
import sys
from pathlib import Path
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as r

r.start('CraftingReview')
r.setup_stage()
specs=[('Rope_v01','밧줄'),('FiberBag_v01','섬유 가방'),('ClayPot_v01','점토 냄비'),
       ('DryingRack_v01','건조대'),('RainCover_v01','방수 덮개')]
font=bpy.data.fonts.load('C:/Windows/Fonts/malgun.ttf')
ink=r.material('Warm charcoal captions',(.07,.055,.03))
for i,(key,label) in enumerate(specs):
    source=r.ROOT/'Art/Blender/Resources'/key/(key+'.blend')
    with bpy.data.libraries.load(str(source),link=False) as (available,target):
        target.collections=['Model_'+key]
    instance=bpy.data.objects.new('Review '+key,None)
    instance.instance_type='COLLECTION'
    instance.instance_collection=target.collections[0]
    bpy.context.scene.collection.objects.link(instance)
    instance.location.x=(i-2)*2.25
    text=bpy.data.curves.new(label,'FONT')
    text.body=label
    text.font=font
    text.align_x='CENTER'
    text.size=.22
    text.materials.append(ink)
    obj=bpy.data.objects.new('Caption '+label,text)
    r.stage.objects.link(obj)
    obj.location=((i-2)*2.25,-.9,.02)
    obj.rotation_euler=(math.radians(55),0,0)
scene=bpy.context.scene
target=Vector((0,0,.65))
scene.camera.location=target+Vector((0,-12,8))
scene.camera.rotation_euler=(target-scene.camera.location).to_track_quat('-Z','Y').to_euler()
scene.camera.data.ortho_scale=11.8
scene.render.resolution_x=2200
scene.render.resolution_y=900
scene.render.resolution_percentage=100
scene.cycles.samples=32
out=r.ROOT/'Art/Blender/Crafting_Review_v01'
out.mkdir(parents=True,exist_ok=True)
scene.render.filepath=str(out/'comparison.png')
bpy.ops.render.render(write_still=True)
print('CRAFTING_PROP_COMPARISON_OK',flush=True)
