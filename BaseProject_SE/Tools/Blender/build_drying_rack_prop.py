import math
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as r

r.start('DryingRack_v01')
for sign in [-1,1]:
    for depth in [-1,1]:
        r.tube('Splayed timber support',[(sign*.77,depth*.40,.035),(sign*.72,depth*.22,1.02),
               (sign*.66,0,1.93)], [.075,.068,.058],r.palette['wood'],12)
    r.tube('Side stability brace',[(sign*.75,-.32,.40),(sign*.70,.22,1.23)],.045,r.palette['wood'],10)
r.tube('Uneven main drying beam',[(-.98,0,1.87),(0,-.015,1.92),(.98,0,1.88)],.078,r.palette['wood'],14)
r.tube('Low frame stretcher',[(-.74,.16,.31),(.74,.16,.31)],.045,r.palette['wood'],10)
for sign in [-1,1]:
    for j in range(6):
        r.ring('Rope lashed beam joint',(sign*.69,0,1.82+j*.025),(.105,.10),r.palette['rope'],.012)
for i,x in enumerate([-.43,0,.43]):
    line=r.tube('Drying state hanging cord',[(x,0,1.89),(x,-.015,1.49),(x,.005,.87)],.009,r.palette['rope'],7)
    line['visibility_state']='drying_or_ready'
    if i==0:
        for z in [1.43,1.18,.94]:
            food=r.ell('Hanging banana slice',(x,-.02,z),(.13,.025,.075),r.palette['food'])
            food['visibility_state']='drying_or_ready'
    elif i==1:
        for z in [1.39,1.1]:
            food=r.ell('Drying mushroom cap',(x,-.025,z),(.15,.08,.06),r.palette['clay'])
            food['visibility_state']='drying_or_ready'
            stem=r.tube('Drying mushroom stem',[(x,0,z),(x,0,z-.15)],.028,r.palette['thread'])
            stem['visibility_state']='drying_or_ready'
    else:
        for j in range(3):
            food=r.tube('Hanging seaweed strip',[(x+(j-1)*.075,0,1.42),(x+(j-1)*.06,-.03,1.13),
                       (x+(j-1)*.085,.02,.86)],[.027,.04,.018],r.palette['kelp'],6)
            food['visibility_state']='drying_or_ready'
r.finish('DryingRack_v01','건조대',state_views=True)
