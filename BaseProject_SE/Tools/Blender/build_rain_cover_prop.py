import math
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as r

r.start('RainCover_v01')
vertices=[]
rows=[(.16,1.02),(.35,.9),(.48,.7),(.55,.43),(.60,.10)]
for radius,z in rows:
    for j in range(80):
        a=j*math.tau/80
        fold=1+.05*math.sin(a*10)+.018*math.sin(a*17)
        # A raised rear hem leaves room for the monkey's tail.
        tail_gap=.10*max(0,math.sin(a))**14 if z<.2 else 0
        vertices.append((radius*math.cos(a)*fold,radius*.87*math.sin(a)*fold,
                         z+.025*math.sin(a*7)+tail_gap))
faces=[]
for row in range(len(rows)-1):
    for j in range(80):
        a=row*80+j;b=row*80+(j+1)%80
        faces.append((a,b,b+80,a+80))
body=r.mesh('Waxed poncho drape',vertices,faces,r.palette['green'])
solid=body.modifiers.new('Fabric thickness','SOLIDIFY');solid.thickness=.012
r.tube('Bound flowing hem',[vertices[4*80+j%80] for j in range(81)],.014,r.palette['trim'],8)
verts=[]
longitudes=96
rows_count=64
for row in range(rows_count+1):
    t=row/rows_count*.997
    radius=math.sqrt(1-t*t)
    for j in range(longitudes+1):
        a=j/longitudes*math.pi
        verts.append((.33*radius*math.cos(a),-.20+.52*t,.80+.08*math.sin(t*math.pi)+.77*radius*math.sin(a)))
faces=[]
for row in range(rows_count):
    for j in range(longitudes):
        a=row*(longitudes+1)+j
        corners=(a,a+1,a+longitudes+2,a+longitudes+1)
        center=[sum(verts[k][axis] for k in corners)/4 for axis in range(3)]
        ear_open=abs(center[0])>.22 and ((center[1]-.06)/.085)**2+((center[2]-1.25)/.10)**2<1
        if not ear_open:
            faces.append(corners)
hood=r.mesh('Soft arched hood with rounded ear openings',verts,faces,r.palette['green'])
solid=hood.modifiers.new('Hood fabric thickness','SOLIDIFY');solid.thickness=.013
r.tube('Continuous bound hood opening',[verts[j] for j in range(longitudes+1)],.012,r.palette['trim'],8)
for sign in [-1,1]:
    border=[]
    for j in range(97):
        a=j/96*math.tau
        y=.06+.085*math.cos(a)
        z=1.25+.10*math.sin(a)
        t=(y+.20)/.52
        radius=math.sqrt(1-t*t)
        x=sign*.33*radius*math.sqrt(max(0,1-((z-(.80+.08*math.sin(t*math.pi)))/(.77*radius))**2))
        border.append((x,y,z))
    r.tube('Bound round ear opening',border,.011,r.palette['trim'],7)
for sign in [-1,1]:
    r.tube('Hood draw cord',[(sign*.12,-.15,1.03),(sign*.13,-.37,.84),(sign*.11,-.48,.70)],.010,r.palette['rope'],8)
    r.ell('Wooden cord end',(sign*.11,-.48,.70),(.019,.017,.035),r.palette['woodlight'])
for z,y in [(.86,-.36),(.72,-.45)]:
    r.tube('Short front clasp',[(-.065,y,z),(.065,y,z)],.015,r.palette['trim'],8)
r.finish('RainCover_v01','방수 덮개',True)
