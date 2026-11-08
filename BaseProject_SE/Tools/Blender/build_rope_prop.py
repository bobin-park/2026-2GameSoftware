import math
import sys
from pathlib import Path
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as r

r.start('Rope_v01')
center=[]
for i in range(481):
    t=i/480
    a=t*math.tau*2.7
    radius=.18+.36*t
    center.append(Vector((radius*math.cos(a),radius*math.sin(a),.055+.012*math.sin(a*2))))
for strand in range(3):
    points=[]
    for i,p in enumerate(center):
        t=i/480
        a=t*math.tau*2.7
        twist=t*math.tau*42+strand*math.tau/3
        points.append(p+Vector((math.cos(a)*math.cos(twist)*.022,
                               math.sin(a)*math.cos(twist)*.022,math.sin(twist)*.022)))
    r.tube('Continuous twisted fibre strand '+str(strand),points,.018,r.palette['rope'],8)
end=center[-1]
for i in range(12):
    a=i*2.4
    r.tube('Short frayed rope end',[end,end+Vector((.04,.03,.015)),
           end+Vector((.10+.02*math.cos(a),.045+.035*math.sin(a),.02+.01*math.sin(a)))],
           [.003,.002,.0005],r.palette['thread'],5)
r.finish('Rope_v01','밧줄')
