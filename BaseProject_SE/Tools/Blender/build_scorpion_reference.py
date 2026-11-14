"""Independent sculptural scorpion study from the supplied three-view reference."""
import sys, math, random
from pathlib import Path
import bpy
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as p
p.start('ScorpionReference')
rng=random.Random(42)
gold=p.material('Ochre armor',(.42,.145,.025))
rust=p.material('Red brown chitin',(.22,.065,.026))
dark=p.material('Deep joint and horn',(.105,.029,.016))
eye=p.material('Black glass eyes',(.006,.004,.002),roughness=.12)
for mat in (gold,rust,dark):
    for n in mat.node_tree.nodes:
        if n.type=='TEX_NOISE':
            n.inputs['Scale'].default_value=7
            n.inputs['Detail'].default_value=3
        if n.type=='BUMP':
            n.inputs['Strength'].default_value=.25
            n.inputs['Distance'].default_value=.025
    # Small uneven painted flecks, anchored in object coordinates.
    nodes=mat.node_tree.nodes; links=mat.node_tree.links
    shader=nodes['Principled BSDF']
    old=shader.inputs['Base Color'].links[0].from_socket
    spots=nodes.new('ShaderNodeTexVoronoi'); spots.inputs['Scale'].default_value=32
    ramp=nodes.new('ShaderNodeValToRGB')
    ramp.color_ramp.elements[0].position=.12
    ramp.color_ramp.elements[0].color=(.46,.37,.28,1)
    ramp.color_ramp.elements[1].position=.25
    ramp.color_ramp.elements[1].color=(1,1,1,1)
    links.new(spots.outputs['Distance'],ramp.inputs[0])
    mix=nodes.new('ShaderNodeMixRGB'); mix.blend_type='MULTIPLY'; mix.inputs[0].default_value=.44
    links.new(old,mix.inputs[1]); links.new(ramp.outputs[0],mix.inputs[2])
    links.new(mix.outputs[0],shader.inputs['Base Color'])

def mesh(name,verts,faces,mat):
    o=p.mesh(name,verts,faces,mat,False)
    b=o.modifiers.new('Narrow chipped edge','BEVEL'); b.width=.014; b.segments=2
    o.modifiers.new('Weighted facet normals','WEIGHTED_NORMAL')
    return o

def tube(name,points,radii,mat,sides=8):
    o=p.tube(name,points,radii,mat,sides)
    for f in o.data.polygons: f.use_smooth=False
    b=o.modifiers.new('Small edge bevel','BEVEL'); b.width=.012; b.segments=2
    return o

def plate(name,at,w,l,h):
    outline=[(-.90,-.52),(-.83,-.70),(-.60,-.78),(-.54,-.73),(-.27,-.94),
             (.03,-1.15),(.34,-.90),(.62,-.74),(.68,-.80),(.91,-.56),
             (1,.03),(.94,.30),(.69,.80),(.21,.91),(-.25,.84),(-.71,.76),(-1,.16)]
    count=len(outline)
    verts=[]
    for ring,(scale,z) in enumerate([(1,0),(.96,.045),(.71,h*.70),(.34,h*.96)]):
        for k,(x,y) in enumerate(outline):
            irregular=.012*math.sin(k*4.3+ring*2.1)
            verts.append((at[0]+x*w*scale,at[1]+y*l*scale,
                          at[2]+z+irregular-.055*max(0,-y)))
    verts.append((at[0]-.045,at[1]+.02,at[2]+h))
    faces=[]
    for r in range(3):
        for i in range(count): faces.append((r*count+i,r*count+(i+1)%count,(r+1)*count+(i+1)%count,(r+1)*count+i))
    for i in range(count): faces.append((3*count+i,3*count+(i+1)%count,4*count))
    faces.append(tuple(reversed(range(count))))
    return mesh(name,verts,faces,gold)

def sculpted_claw(side):
    # Single volume from swollen palm to fixed curved blade. Color boundary follows
    # the shell itself instead of adding a separate flat plaque to a round palm.
    x,y=side*1.03,-1.28
    centers=[(0,.30,.49),(.06,.12,.53),(.15,-.13,.52),(.23,-.38,.43),
             (.22,-.60,.32),(.09,-.80,.24),(-.12,-.94,.23),(-.28,-.97,.25)]
    widths=[.20,.37,.42,.32,.21,.12,.055,.002]
    heights=[.17,.28,.32,.26,.19,.11,.052,.002]
    verts=[]; n=14
    for r,((cx,cy,cz),w,h) in enumerate(zip(centers,widths,heights)):
        before=Vector(centers[max(0,r-1)]); after=Vector(centers[min(len(centers)-1,r+1)])
        tangent=(after-before).normalized(); outward=Vector((-tangent.y,tangent.x,0)).normalized()
        for k in range(n):
            a=k*math.tau/n
            wear=1+.023*math.sin(k*5.1+r*3.7)
            q=Vector((cx,cy,cz))+outward*(math.cos(a)*w*wear)+Vector((0,0,math.sin(a)*h*wear))
            verts.append((x+side*q.x,y+q.y,q.z))
    faces=[]; ids=[]
    for r in range(len(centers)-1):
        for k in range(n):
            faces.append((r*n+k,r*n+(k+1)%n,(r+1)*n+(k+1)%n,(r+1)*n+k))
            # Ochre shell wraps over top and outside; reddish cutting blade exposed.
            ids.append(1 if r<4 and 0<=k<=6 and not(r==3 and k>4) else 0)
    faces += [tuple(reversed(range(n))),tuple((len(centers)-1)*n+k for k in range(n))]
    obj=mesh('Continuous armored crescent claw',verts,faces,rust)
    obj.data.materials.append(gold)
    for f,idx in zip(obj.data.polygons,ids): f.material_index=idx
    tube('Opposing pincer blade',[(x-side*.20,y-.03,.46),(x-side*.34,y-.24,.40),
         (x-side*.31,y-.43,.32),(x-side*.15,y-.60,.28)], [.18,.165,.11,.003],rust,12)
    for j in range(3):
        tube('Inner pincer cutting tooth',[(x-side*.04,y-.24-j*.13,.40),
             (x-side*.15,y-.29-j*.13,.38)],[.052,.003],dark)

p.ell('Low broad body',(0,.13,.50),(.66,.91,.29),rust)
for i in reversed(range(5)):
    plate('Overlapping shield %d'%i,(0,-.31+i*.29,.64),.68-i*.065,.32,.28)
p.ell('Face',(0,-.68,.48),(.47,.27,.21),rust)
plate('Angular head shield',(0,-.66,.65),.66,.39,.25)
for s in (-1,1):
    p.ell('Recessed eye',(s*.30,-1.00,.59),(.089,.053,.082),eye)
    tube('Chelicera',[(s*.16,-.88,.42),(s*.22,-1.03,.31),(s*.12,-1.09,.27)],[.095,.068,.002],dark)
    for i in range(4):
        y=-.44+i*.39
        a=(s*.54,y,.49); b=(s*.96,y+(i-1.5)*.17,.72)
        c=(s*1.23,y+(i-1.5)*.24,.34); d=(s*1.34,y+(i-1.5)*.29,.025)
        p.ell('Coxa',a,(.16,.14,.14),rust)
        tube('Angular upper leg',[a,tuple(Vector(a).lerp(Vector(b),.4)),b],[.105,.15,.09],rust)
        p.ell('Knee',b,(.10,.10,.10),dark)
        tube('Tibia',[b,tuple(Vector(b).lerp(Vector(c),.3)),c],[.075,.12,.08],rust)
        tube('Tapered foot',[c,tuple(Vector(c).lerp(Vector(d),.5)),d],[.085,.07,.003],rust)
    tube('Pincer arm',[(s*.48,-.65,.49),(s*.80,-.94,.45),(s*.96,-1.12,.40)],[.16,.19,.14],rust)
    sculpted_claw(s)

pts=[(0,1.02,.58),(0,1.40,.87),(0,1.66,1.31),(0,1.68,1.80),(0,1.43,2.21),(0,1.01,2.42),(0,.64,2.36)]
for i in range(6):
    a,b=map(Vector,pts[i:i+2]); r=.25-i*.009
    p.ell('Tail joint',a,(r*.83,)*3,dark)
    tube('Angular tail armor',[a.lerp(b,.08),a.lerp(b,.26),a.lerp(b,.76),a.lerp(b,.96)],
         [r*.74,r,r*.96,r*.70],gold,7)
tube('Curved venom barb',[(0,.66,2.37),(0,.43,2.29),(0,.25,2.07),(0,.20,1.84),(0,.15,1.69)],
     [.18,.20,.135,.06,.002],dark,11)

p.setup_stage()
scene=bpy.context.scene
scene.cycles.samples=32
scene.view_settings.exposure=-.65
scene.render.resolution_x=1200; scene.render.resolution_y=1100
scene.camera.data.ortho_scale=5.15
target=Vector((0,-.25,1.0))
folder=p.ROOT/'Art/Blender/ScorpionReference'
folder.mkdir(parents=True,exist_ok=True)
def camera(pos):
    scene.camera.location=target+Vector(pos)
    scene.camera.rotation_euler=(target-scene.camera.location).to_track_quat('-Z','Y').to_euler()
camera((3.4,-6,4.9))
scene['scope']='Reference modeling review; no game integration or animation yet'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(folder/'ScorpionReference.blend'))
for name,pos in [('hero',(3.4,-6,4.9)),('side',(7,-1,2.5)),('front',(0,-7,3.8))]:
    camera(pos); scene.render.filepath=str(folder/(name+'.png'))
    bpy.ops.render.render(write_still=True)
bpy.ops.wm.open_mainfile(filepath=str(folder/'ScorpionReference.blend'))
print('SCORPION_REFERENCE_REOPEN_OK',flush=True)

