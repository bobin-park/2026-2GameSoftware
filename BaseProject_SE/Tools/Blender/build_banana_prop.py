"""Independent hand-painted ripe banana bunch; no ground patch or container."""
import math
import sys
from pathlib import Path
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as r

r.start('Banana_v01')
peel=r.material('Warm ripe banana peel',(.77,.50,.035),roughness=.64)
seam=r.material('Muted golden peel seams',(.43,.28,.025))
tip=r.material('Dry umber banana tips',(.105,.052,.012))
stem=r.material('Olive golden cut stalk',(.23,.24,.045))
nodes=peel.node_tree.nodes
links=peel.node_tree.links
ramp=next(n for n in nodes if n.type=='VALTORGB')
ramp.color_ramp.elements[0].position=.15
ramp.color_ramp.elements[0].color=(.65,.38,.018,1)
ramp.color_ramp.elements[1].position=.82
ramp.color_ramp.elements[1].color=(.88,.62,.045,1)
bump=next(n for n in nodes if n.type=='BUMP')
bump.inputs['Strength'].default_value=.035
bump.inputs['Distance'].default_value=.002

for fruit,angle in enumerate([-.24,0,.25]):
    ca,sa=math.cos(angle),math.sin(angle)
    def centre(t):
        x=1.11*t
        return Vector((-.56+x*ca,-.04+x*sa,.12+.33*(2*t-1)**2+fruit*.045*math.sin(math.pi*t)))
    def radius(t):
        return .018+.108*math.sin(math.pi*t)**.65
    vertices=[]
    frames=[]
    for row in range(49):
        t=row/48
        tangent=(centre(min(1,t+.001))-centre(max(0,t-.001))).normalized()
        side=Vector((-sa,ca,0))
        up=tangent.cross(side).normalized()
        frames.append((side,up))
        for j in range(30):
            a=j*math.tau/30
            rib=1+.035*math.cos(a*5)
            vertices.append(centre(t)+radius(t)*rib*(math.cos(a)*side+math.sin(a)*up))
    faces=[]
    for row in range(48):
        for j in range(30):
            a=row*30+j;b=row*30+(j+1)%30
            faces.append((a,b,b+30,a+30))
    faces += [tuple(reversed(range(30))),tuple(48*30+j for j in range(30))]
    banana=r.mesh('Ripe curved banana '+str(fruit+1),vertices,faces,peel)
    for seam_index in [0,2]:
        a=(seam_index+.2)*math.tau/5
        points=[]
        for row in range(4,46):
            t=row/48
            side,up=frames[row]
            points.append(centre(t)+radius(t)*1.025*(math.cos(a)*side+math.sin(a)*up))
        r.tube('Fine longitudinal peel ridge',points,.0026,seam,6)
    end=centre(1)
    r.ell('Small dried blossom cap',end,(.012,.021,.020),tip)
    start=centre(0)
    r.tube('Individual fruit neck',[start,start+Vector((-.035,0,.065)),Vector((-.61,-.04,.57))],
           [.020,.022,.027],stem,10)
r.tube('Short shared banana stalk',[(-.61,-.04,.54),(-.64,-.035,.63),(-.63,-.03,.69)],
       [.047,.043,.038],stem,12)
r.ell('Dry cut stalk end',(-.63,-.03,.691),(.035,.031,.009),tip)
r.finish('Banana_v01','바나나',True)
