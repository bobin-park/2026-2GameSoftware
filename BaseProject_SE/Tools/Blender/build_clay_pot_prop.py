import math
import sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as r

r.start('ClayPot_v01')
pot=r.lathe('Thick hollow terracotta cooking pot',[(.04,.025),(.22,.025),(.34,.10),(.43,.27),
            (.44,.43),(.37,.61),(.30,.70),(.32,.74),(.31,.78),(.265,.78),(.255,.73),
            (.26,.69),(.32,.59),(.385,.43),(.375,.28),(.27,.14),(.14,.10),(.04,.10)],r.palette['clay'])
pot.data.materials.append(r.palette['soot'])
for face in pot.data.polygons:
    if face.center.z<.12:
        face.material_index=1
r.ring('Hand rolled thick rim',(0,0,.76),(.29,.29),r.palette['clay'],.027)
for sign in [-1,1]:
    points=[]
    for j in range(41):
        t=j/40*math.pi
        points.append((sign*(.36+.22*math.sin(t)),0,.46+.13*math.cos(t)))
    r.tube('Solid clay loop handle',points,.045,r.palette['clay'],14)
for z in [.62,.65]:
    r.ring('Subtle thrown clay band',(0,0,z),(.36 if z<.64 else .34,)*2,r.palette['clay'],.008)
r.finish('ClayPot_v01','점토 냄비')
