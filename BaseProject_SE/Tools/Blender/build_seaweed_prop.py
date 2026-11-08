"""Fresh undulating seaweed fronds, without a soil/stone base."""
import math
import sys
from pathlib import Path
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as r

r.start('Seaweed_v01')
olive=r.material('Fresh olive seaweed',(.075,.135,.025),roughness=.41)
dark=r.material('Deep green folded seaweed',(.032,.078,.021),roughness=.43)
light=r.material('Golden olive seaweed midrib',(.17,.18,.033),roughness=.48)
for blade,(angle,length,lean) in enumerate([(-.65,.83,-.10),(-.32,1.00,-.05),
                                           (.05,1.15,.12),(.42,.96,.06),(.78,.78,.14)]):
    ca,sa=math.cos(angle),math.sin(angle)
    def centre(t):
        return Vector((.035*(blade-2)+lean*t+.08*math.sin(t*3+blade)*t,
                       .018*(blade-2)+.12*math.sin(t*2.8+blade)*t,
                       .025+length*t))
    vertices=[]
    for row in range(49):
        t=row/48
        width=(.035+.14*math.sin(math.pi*t)**.65)*min(1,t*8+.05)
        width*=.77+.23*math.cos(t*math.pi*14)
        for column in range(9):
            u=column/4-1
            fold=.045*math.sin(t*math.pi*12+blade)*abs(u)**1.5
            vertices.append(centre(t)+Vector((ca*width*u,sa*width*u+fold,.018*math.sin(u*math.pi))))
    faces=[]
    for row in range(48):
        for j in range(8):
            a=row*9+j
            faces.append((a,a+1,a+10,a+9))
    obj=r.mesh('Wavy lobed seaweed blade '+str(blade+1),vertices,faces,olive if blade%2==0 else dark)
    solid=obj.modifiers.new('Soft fleshy leaf thickness','SOLIDIFY')
    solid.thickness=.009
    r.tube('Continuous flexible midrib',[centre(j/48) for j in range(49)],
           [.009*(1-j/60) for j in range(49)],light,8)
    r.tube('Short gathered stipe',[(.035*(blade-2),.018*(blade-2),.025),
                                 (.025*(blade-2),.014*(blade-2),.11)],.012,light,8)
# Small flexible holdfast strands belong to the plant; no earth disc is used.
for j in range(7):
    a=j*math.tau/7
    r.tube('Natural holdfast tendril',[(0,0,.045),(.045*math.cos(a),.045*math.sin(a),.022),
             (.09*math.cos(a),.08*math.sin(a),.014)], [.008,.006,.003],dark,7)
r.finish('Seaweed_v01','미역',True)
