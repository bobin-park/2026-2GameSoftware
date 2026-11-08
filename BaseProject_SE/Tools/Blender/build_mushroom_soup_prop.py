"""Mushroom/seaweed soup in an independent copy of the approved clay pot."""
import bpy
import math
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as r

r.start('MushroomSoup_v01')
source=r.ROOT/'Art/Blender/Resources/ClayPot_v01/ClayPot_v01.blend'
with bpy.data.libraries.load(str(source),link=False) as (src,dst):
    dst.collections=['Model_ClayPot_v01']
loaded=dst.collections[0]
for obj in list(loaded.objects):
    loaded.objects.unlink(obj)
    r.model.objects.link(obj)
bpy.data.collections.remove(loaded)
broth=r.material('Warm golden vegetable broth',(.28,.24,.085),roughness=.28)
cap=r.material('Cooked chestnut mushroom cap',(.29,.115,.035),roughness=.46)
flesh=r.material('Tender cream mushroom flesh',(.58,.48,.29),roughness=.61)
kelp=r.material('Cooked dark olive seaweed',(.045,.09,.018),roughness=.38)
oil=r.material('Small warm broth glints',(.55,.39,.10),roughness=.23)
r.lathe('Filled broth with soft meniscus',[(.015,.695),(.12,.698),(.21,.700),(.264,.707)],broth,80)
for i,(x,y,angle) in enumerate([(-.11,-.07,-.3),(.09,.055,.5),(.10,-.115,-.55)]):
    mushroom=r.ell('Cooked mushroom cap',(x,y,.726),(.082,.057,.033),cap)
    mushroom.rotation_euler.z=angle
    cut=r.ell('Visible pale mushroom cut',(x,y-.024,.737),(.067,.027,.012),flesh)
    cut.rotation_euler.z=angle
    r.tube('Tender mushroom stem',[(x,y,.723),(x+.035*math.sin(angle),y-.065,.714)],.019,flesh,10)
    for j in range(3):
        r.tube('Fine mushroom gill',[(x+(j-1)*.018,y-.032,.748),
                                   (x+(j-1)*.015,y-.048,.745)],.0017,cap,5)
for i in range(7):
    a=i*2.3
    radius=.10+.026*(i%3)
    points=[]
    for j in range(13):
        t=j/12
        x=radius*math.cos(a)+.085*(t-.5)
        y=radius*math.sin(a)+.024*math.sin(t*math.pi*2+i)
        points.append((x,y,.711+.008*math.sin(t*math.pi)))
    ribbon=[]
    for j,(x,y,z) in enumerate(points):
        width=.005+.010*math.sin(math.pi*j/12)
        ribbon.extend([(x,y-width,z),(x,y+width,z+.003*math.sin(j))])
    obj=r.mesh('Flat curled seaweed in broth',ribbon,
               [(j*2,j*2+1,j*2+3,j*2+2) for j in range(12)],kelp)
    thickness=obj.modifiers.new('Cooked leaf thickness','SOLIDIFY')
    thickness.thickness=.003
for i in range(11):
    a=i*2.399
    radius=.07+.14*(i%5)/5
    r.ell('Small broth oil bead',(radius*math.cos(a),radius*math.sin(a),.709),
          (.008,.006,.0018),oil)
bpy.context.scene['derived_container']='Independent copy of approved ClayPot_v01; original unchanged'
bpy.context.scene.cycles.samples=24
r.finish('MushroomSoup_v01','버섯 미역 수프',True)
