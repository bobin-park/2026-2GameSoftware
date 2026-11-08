"""Compare four independent approved-stage food sources with common lighting."""
import bpy
import math
import sys
from pathlib import Path
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as r

r.start('FoodReview')
r.setup_stage()
specs=[('Banana_v01','바나나'),('Seaweed_v01','미역'),
       ('MushroomSoup_v01','버섯 미역 수프'),('BananaSkewer_v01','구운 바나나 꼬치')]
font=bpy.data.fonts.load('C:/Windows/Fonts/malgun.ttf')
ink=r.material('Warm charcoal food captions',(.07,.055,.03))
for i,(key,label) in enumerate(specs):
    path=r.ROOT/'Art/Blender/Resources'/key/(key+'.blend')
    with bpy.data.libraries.load(str(path),link=False) as (src,dst):
        dst.collections=['Model_'+key]
    instance=bpy.data.objects.new('Review '+key,None)
    instance.instance_type='COLLECTION'
    instance.instance_collection=dst.collections[0]
    bpy.context.scene.collection.objects.link(instance)
    instance.location.x=(i-1.5)*2.25
    text=bpy.data.curves.new(label,'FONT')
    text.body=label
    text.font=font
    text.align_x='CENTER'
    text.size=.20
    text.materials.append(ink)
    obj=bpy.data.objects.new('Caption '+label,text)
    r.stage.objects.link(obj)
    obj.location=((i-1.5)*2.25,-.8,.02)
    obj.rotation_euler=(math.radians(55),0,0)
scene=bpy.context.scene
target=Vector((0,0,.45))
scene.camera.location=target+Vector((0,-12,9.8))
scene.camera.rotation_euler=(target-scene.camera.location).to_track_quat('-Z','Y').to_euler()
scene.camera.data.ortho_scale=9.5
scene.render.resolution_x=2000
scene.render.resolution_y=900
scene.render.resolution_percentage=100
out=r.ROOT/'Art/Blender/Food_Review_v01'
out.mkdir(parents=True,exist_ok=True)
scene.render.filepath=str(out/'comparison.png')
bpy.ops.render.render(write_still=True)
print('FOOD_PROP_COMPARISON_OK',flush=True)
