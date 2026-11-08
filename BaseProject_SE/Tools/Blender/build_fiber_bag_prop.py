import math
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as r

r.start('FiberBag_v01')
vertices=[]
profile=[(.22,.03),(.35,.11),(.42,.32),(.43,.56),(.37,.82),(.27,1.0),(.25,1.07)]
for radius,z in profile:
    for j in range(64):
        a=j*math.tau/64
        wrinkle=1+.035*math.sin(a*11+z*5)
        vertices.append((radius*math.cos(a)*wrinkle,radius*.72*math.sin(a)*wrinkle,z))
faces=[]
for row in range(len(profile)-1):
    for j in range(64):
        a=row*64+j;b=row*64+(j+1)%64
        faces.append((a,b,b+64,a+64))
faces.append(tuple(reversed(range(64))))
body=r.mesh('Soft woven drawstring pack',vertices,faces,r.palette['cloth'])
solid=body.modifiers.new('Fabric thickness','SOLIDIFY');solid.thickness=.015
r.ring('Rolled fabric mouth',(0,0,1.065),(.255,.185),r.palette['trim'],.025)
r.ring('Gathered cord through hem',(0,0,1.04),(.272,.20),r.palette['rope'],.012)
for sign in [-1,1]:
    r.tube('Padded shoulder strap',[(sign*.19,.13,1.0),(sign*.29,.36,.89),
           (sign*.30,.43,.50),(sign*.23,.34,.18)],.047,r.palette['trim'],12)
    r.tube('Hanging draw cord',[(sign*.04,-.19,1.04),(sign*.09,-.28,.9),
           (sign*.10,-.30,.76)],.012,r.palette['rope'],8)
    r.ell('Draw cord knot',(sign*.10,-.30,.76),(.026,.021,.023),r.palette['rope'])
    for j in range(16):
        z=.16+j*.045
        y=-.72*(.37 if z<.8 else .32)
        r.tube('Side seam stitch',[(sign*.23,y-.01,z),(sign*.25,y-.01,z+.015)],.003,r.palette['thread'],5)
r.ell('Reinforced front pocket',(0,-.297,.43),(.245,.035,.22),r.palette['trim'])
r.ell('Woven pocket flap',(0,-.327,.56),(.26,.025,.075),r.palette['cloth'])
r.ell('Simple wood toggle',(0,-.36,.51),(.045,.017,.017),r.palette['woodlight'])
r.finish('FiberBag_v01','섬유 가방',True)
