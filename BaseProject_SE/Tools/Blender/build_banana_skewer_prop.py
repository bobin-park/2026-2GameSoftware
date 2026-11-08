"""Roasted banana sections with caramelised ridges and a natural wood skewer."""
import bpy
import math
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as r

r.start('BananaSkewer_v01')
roast=r.material('Golden caramelised banana',(.65,.27,.025),roughness=.40)
cut=r.material('Warm pale banana cut flesh',(.78,.60,.27),roughness=.53)
char=r.material('Soft dark toasted grill marks',(.095,.043,.012),roughness=.71)
seed=r.material('Tiny toasted banana seed centres',(.20,.09,.025))
wood=r.material('Clean pale twig skewer',(.36,.22,.085),roughness=.76)
r.tube('Pointed natural wood skewer',[(-.83,0,.15),(-.65,0,.155),(.64,0,.16),(.87,0,.16)],
       [.020,.018,.015,.0015],wood,10)
for chunk,cx in enumerate([-.39,-.035,.32]):
    vertices=[]
    for row in range(13):
        t=row/12
        radius=.115+.022*math.sin(t*math.pi)
        for j in range(40):
            a=j*math.tau/40
            ridge=1+.045*math.cos(a*5)
            vertices.append((cx+(t-.5)*.285,
                             radius*ridge*math.cos(a),
                             .16+radius*.88*ridge*math.sin(a)))
    faces=[]
    for row in range(12):
        for j in range(40):
            a=row*40+j;b=row*40+(j+1)%40
            faces.append((a,b,b+40,a+40))
    faces += [tuple(reversed(range(40))),tuple(12*40+j for j in range(40))]
    obj=r.mesh('Plump roasted banana section '+str(chunk+1),vertices,faces,roast)
    obj.data.materials.append(cut)
    for face in list(obj.data.polygons)[-2:]:
        face.material_index=1
    for mark in [-.055,.045]:
        points=[]
        for j in range(22):
            a=.15+(math.pi-.3)*j/21
            radius=.115+.022*math.sin((mark/.285+.5)*math.pi)
            points.append((cx+mark+.015*math.cos(a),radius*1.025*math.cos(a),
                           .16+radius*.91*math.sin(a)))
        r.tube('Irregular toasted sear stripe',points,.0055,char,7)
    for end in [-1,1]:
        for j in range(3):
            a=j*math.tau/3
            r.ell('Subtle banana seed cross section',(cx+end*.144, .038*math.cos(a),
                   .16+.035*math.sin(a)),(.0025,.006,.007),seed)
r.tube('Small twig grain near grip',[(-.81,-.015,.158),(-.73,-.014,.163),(-.66,-.012,.165)],.0025,char,5)
bpy.context.scene.cycles.samples=24
r.finish('BananaSkewer_v01','구운 바나나 꼬치',True)
