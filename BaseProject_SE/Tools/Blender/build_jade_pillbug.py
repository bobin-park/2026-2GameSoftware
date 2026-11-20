"""Build an editable segmented pill bug. Blender local -Y is forward."""
from pathlib import Path
import math
import bpy
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree

D = Path(__file__).resolve().parents[2] / "Art/Blender/JadePillbug"
D.mkdir(exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
pi, sin, cos = math.pi, math.sin, math.cos

def collection(n):
    c = bpy.data.collections.new(n)
    scene.collection.children.link(c)
    return c

plates = collection("01 | Dorsal armour")
limbs = collection("02 | Walking limbs")
body = collection("03 | Head and sternites")
controls = collection("04 | Articulation")
studio = collection("05 | Render studio")

def move(o,c):
    for old in list(o.users_collection):
        old.objects.unlink(o)
    c.objects.link(o)
    return o

def mat(name, base, rough, detail=False):
    m=bpy.data.materials.new(name)
    m.diffuse_color=(*base,1)
    m.use_nodes=True
    n=m.node_tree.nodes
    link=m.node_tree.links.new
    p=n.get("Principled BSDF")
    p.inputs["Base Color"].default_value=(*base,1)
    p.inputs["Roughness"].default_value=rough
    p.inputs["Coat Weight"].default_value=.23 if detail else .12
    p.inputs["Coat Roughness"].default_value=.26
    if detail:
        tex=n.new("ShaderNodeTexNoise")
        tex.inputs["Scale"].default_value=5.4
        tex.inputs["Detail"].default_value=5
        ramp=n.new("ShaderNodeValToRGB")
        for el,f,pos in zip(ramp.color_ramp.elements,(.62,1.28),(.19,.82)):
            el.position=pos
            el.color=(*(v*f for v in base),1)
        link(tex.outputs["Fac"],ramp.inputs[0])
        link(ramp.outputs[0],p.inputs["Base Color"])
        grain=n.new("ShaderNodeTexNoise")
        grain.inputs["Scale"].default_value=117
        bump=n.new("ShaderNodeBump")
        bump.inputs["Strength"].default_value=.16
        bump.inputs["Distance"].default_value=.006
        link(grain.outputs["Fac"],bump.inputs["Height"])
        link(bump.outputs[0],p.inputs["Normal"])
    return m

shell=mat("Lichen slate | mottled cuticle",(.080,.101,.089),.37,True)
edge=mat("Polished scute lip",(.095,.113,.099),.32,True)
legmat=mat("Smoky jade | limbs",(.084,.103,.093),.41,True)
joint=mat("Graphite membrane",(.035,.044,.041),.54)
face=mat("Soft sage | face",(.17,.191,.165),.4,True)
eye=mat("Obsidian | cornea",(.003,.009,.008),.095)

def empty(n,parent=None):
    o=bpy.data.objects.new(n,None)
    controls.objects.link(o)
    o.empty_display_type='PLAIN_AXES'
    o.empty_display_size=.10
    o.parent=parent
    return o

root=empty("Roll | world X axle")
rigs=[]
parts=[]
def orb(n,pos,scale,m,c,parent):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=40,ring_count=24)
    o=move(bpy.context.object,c)
    o.name=n
    o.parent=parent
    o.location=pos
    o.scale=scale
    o.data.materials.append(m)
    for f in o.data.polygons: f.use_smooth=True
    return o

N=8
span=2*pi/N
A=.48
def curve(t,k):
    return (0,A*sin(k*t)/k,A*(cos(k*t)-1)/k)

for i in range(N):
    t=-pi+(i+.5)*span
    hub=empty("Hinge %02d"%(i+1),root)
    rigs.append((hub,t))
    w=[.79,.92,1,1.04,1.04,.99,.91,.92][i]
    def shellverts(k,blend,start,end):
        vs=[]
        for layer in range(2):
            for j in range(13):
                v=start+(end-start)*j/12
                for h in range(41):
                    u=(h/40*2-1)*1.40
                    # Flared, softly scalloped side corners; the angular clearance stays positive.
                    d=(v-.5)*(span-.035-.034*(abs(sin(u))**5))
                    radius=1.10*cos(u)-layer*.035
                    rad=radius-A
                    outline_w=w if i != 7 else w*(1-.66*v**1.85)
                    if i == 0:
                        outline_w *= 1.04+.03*v
                    x=(outline_w*(1-blend)+1.08*blend)*sin(u)*(1-layer*.032)
                    # Broad raised brow, rounded rear margins and a fine burnished lip.
                    crown=.018*sin(pi*v)**2*cos(u)**2
                    if i==7:
                        crown-=.24*v**2*(1-blend)*cos(u)
                    extension=(.025*(1-v)**2 if i==0 else 0)*(1-blend)
                    vs.append((x,(A/k+rad+crown)*sin(k*d)-extension,
                               (A/k+rad+crown)*cos(k*d)-A/k))
        return vs
    parts.append([])
    intervals=[(0,1)] if i<7 else [(0,.22),(.238,.45),(.468,.66),(.678,.82),(.838,1)]
    for index,(start,end) in enumerate(intervals,1):
        verts=shellverts(.14,0,start,end)
        faces=[]
        widths=41
        per=13*41
        for layer in range(2):
            for j in range(12):
                for h in range(40):
                    a=layer*per+j*41+h
                    f=(a,a+1,a+42,a+41)
                    faces.append(f if layer==0 else f[::-1])
        outline=list(range(41))+[j*41+40 for j in range(1,13)]+list(range(per-2,per-42,-1))+[j*41 for j in range(11,0,-1)]
        for a,b in zip(outline,outline[1:]+outline[:1]):
            faces.append((b,a,a+per,b+per))
        me=bpy.data.meshes.new("Scute surface %02d"%i)
        me.from_pydata(verts,[],faces)
        me.update()
        o=bpy.data.objects.new(("Scute %02d"%(i+1) if i < 7 else "Scute pleon %02d"%index),me)
        plates.objects.link(o)
        o.parent=hub
        me.materials.append(shell)
        me.materials.append(edge)
        for f in me.polygons:
            f.use_smooth=True
            if f.index>=960 or f.index//40==11: f.material_index=1
        o.shape_key_add(name="Walking curvature")
        key=o.shape_key_add(name="Closed curvature")
        for p,v in zip(key.data,shellverts(1,1,start,end)): p.co=v
        bevel=o.modifiers.new("Rounded cut edges","BEVEL")
        bevel.width=.009
        bevel.segments=3
        parts[i].append(key)
    # A smaller inner ring segments the exposed underside.
    belly=orb("Sternite %02d"%i,(0,0,.29),(.26*w,.10,.072),joint,body,hub)
    if i==0:
        head=orb("Mask | cheek and brow",(0,-.175,-.015),(.57,.405,.323),face,body,hub)
        for s in (-1,1):
            orb("Eye "+str(s),(s*.445,-.404,.083),(.087,.076,.088),eye,body,hub)
        orb("Rounded rostrum",(0,-.567,-.072),(.121,.041,.043),face,body,hub)
        # Elbowed sensory flagella tuck against the lateral face before the plates close.
        for side in (-1,1):
            def antenna_points(fold):
                coords=[(.29,-.50,.035),(.38,-.61,.065),(.56,-.84,.105),
                        (.68,-.94,.076),(.75,-1.09,.042)]
                tucked=[(.29,-.50,.035),(.37,-.461,.075),(.475,-.355,.116),
                        (.502,-.248,.107),(.531,-.13,.085)]
                return [Vector((side*(x*(1-fold)+xx*fold), y*(1-fold)+yy*fold,
                                z*(1-fold)+zz*fold)) for (x,y,z),(xx,yy,zz) in zip(coords,tucked)]
            def feeler_surface(fold):
                path=antenna_points(fold)
                verts=[]
                for n,(pt,rad) in enumerate(zip(path,(.027,.036,.031,.021,.004))):
                    axis=(path[min(n+1,4)]-path[max(n-1,0)]).normalized()
                    u=axis.cross(Vector((0,0,1))).normalized()
                    v=axis.cross(u)
                    for j in range(12):
                        verts.append(pt+rad*(u*cos(2*pi*j/12)+v*sin(2*pi*j/12)))
                return verts
            faces=[tuple(reversed(range(12))),tuple(range(48,60))]
            faces.extend((n*12+j,n*12+(j+1)%12,(n+1)*12+(j+1)%12,(n+1)*12+j)
                         for n in range(4) for j in range(12))
            mesh=bpy.data.meshes.new("Sensory flagellum")
            mesh.from_pydata(feeler_surface(0),[],faces)
            mesh.update()
            feeler=bpy.data.objects.new("Antenna "+str(side),mesh)
            body.objects.link(feeler)
            feeler.parent=hub
            mesh.materials.append(legmat)
            for poly in mesh.polygons: poly.use_smooth=True
            feeler.shape_key_add(name="Extended")
            folded=feeler.shape_key_add(name="Fold alongside cheek")
            for pt,co in zip(folded.data,feeler_surface(1)): pt.co=co

    if i<7:
        for s in (-1,1):
            # Three rigid, tapered links, with physical clearance at every pivot.
            hip=empty("Hip %02d.%s"%(i,s),hub)
            hip.location=(s*.54*w,0,-.136)
            def linkpart(n,par,start,end,r0,r1):
                direction=Vector(end)-Vector(start)
                length=direction.length
                rings=[(.028,r0*.24),(.043,r0*.54),(.073,r0*.86),(.30*length,r0*1.03),
                       (.61*length,r1),(length-.058,r1*.70),(length-.036,r1*.22)]
                v=[]
                for z,r in rings:
                    for a in range(20):
                        ang=a*2*pi/20
                        v.append((r*cos(ang),r*.83*sin(ang),z))
                fs=[tuple(range(19,-1,-1))]
                for j in range(6):
                    for a in range(20):
                        b=(a+1)%20
                        fs.append((j*20+a,j*20+b,(j+1)*20+b,(j+1)*20+a))
                fs.append(tuple(range(120,140)))
                mesh=bpy.data.meshes.new(n)
                mesh.from_pydata(v,[],fs)
                mesh.update()
                o=bpy.data.objects.new(n,mesh)
                limbs.objects.link(o)
                o.parent=par
                o.location=start
                o.rotation_euler=direction.to_track_quat('Z','Y').to_euler()
                mesh.materials.append(legmat)
                for f in mesh.polygons: f.use_smooth=True
                return o
            knee=empty("Knee %02d.%s"%(i,s),hip)
            ankle=empty("Ankle %02d.%s"%(i,s),knee)
            knee.location=(s*.28,0,-.18)
            ankle.location=(s*.053,-.035,-.25)
            linkpart("Femur %02d.%s"%(i,s),hip,(0,0,0),knee.location,.086,.070)
            linkpart("Tibia %02d.%s"%(i,s),knee,(0,0,0),ankle.location,.072,.058)
            linkpart("Tarsus %02d.%s"%(i,s),ankle,(0,0,0),(-s*.075,-.052,-.169),.059,.016)

def pose(frame,q,spin,travel):
    tuck=min(1,q/.42)
    bend=max(0,(q-.36)/.64)
    k=.14+.86*bend
    # Raise the arched back to support the feet, then rotate about the closed sphere centre.
    root.location=(0,travel,(1-q)*.86+q*1.105)
    root.scale=(1,1+.21*(1-q),1-.29*(1-q))
    root.location.z*=root.scale.z
    root.keyframe_insert(data_path='scale',frame=frame)
    root.rotation_euler.x=spin
    root.keyframe_insert(data_path='location',frame=frame)
    root.keyframe_insert(data_path='rotation_euler',frame=frame)
    for i,(hub,t) in enumerate(rigs):
        _,y,z=curve(t,k)
        idlefoot=-.55
        # Flatten walking belly by dropping middle limbs farther than terminal ones.
        hub.location=(0,y,z+A*bend)
        hub.rotation_euler.x=-k*t
        hub.keyframe_insert(data_path='location',frame=frame)
        hub.keyframe_insert(data_path='rotation_euler',frame=frame)
        for key in parts[i]:
            key.value=bend
            key.keyframe_insert(data_path='value',frame=frame)
        if i==0:
            # Retract the face inside the front armour before the two ends close.
            for o in body.objects:
                if o.parent==hub and not o.name.startswith("Sternite"):
                    if "rest" not in o: o["rest"]=list(o.location)
                    if o.name.startswith("Antenna"):
                        key=o.data.shape_keys.key_blocks[1]
                        key.value=tuck
                        key.keyframe_insert(data_path="value",frame=frame)
                    p=Vector(o["rest"])
                    o.location=(p.x*(1-.47*q),p.y*(1-.47*q)-.09-.17*q,p.z-.01*q)
                    o.scale=Vector(o.get("rest_scale",o.scale))*(1-.47*q)
                    if "rest_scale" not in o: o["rest_scale"]=list(o.scale)
                    o.keyframe_insert(data_path='location',frame=frame)
                    o.keyframe_insert(data_path='scale',frame=frame)
        if i<7:
            for s in (-1,1):
                hip=bpy.data.objects["Hip %02d.%s"%(i,s)]
                knee=bpy.data.objects["Knee %02d.%s"%(i,s)]
                ankle=bpy.data.objects["Ankle %02d.%s"%(i,s)]
                hip.location.x=s*((.47 if i==0 else .54)*[.79,.92,1,1.04,1.04,.99,.91,.92][i]*(1-tuck)+.58*tuck)
                hip.location.y=.185 if i==0 else 0
                hip.location.z=((.588-.86-curve(t,.14)[2])/cos(.14*t))*(1-tuck)+.025*tuck
                hip.rotation_euler.x=k*t*(1-tuck)
                hip.rotation_euler.y=s*(2.68*tuck)
                knee.rotation_euler.y=s*(-1.74*tuck)
                ankle.rotation_euler.y=s*(-.90*tuck)
                hip.scale=(1-.19*tuck,)*3
                hip.keyframe_insert(data_path='scale',frame=frame)
                hip.keyframe_insert(data_path='location',frame=frame)
                for o in (hip,knee,ankle): o.keyframe_insert(data_path='rotation_euler',frame=frame)

for frame in range(1,74):
    u=min(1,max(0,(frame-8)/24))
    q=u*u*(3-2*u)
    roll=min(1,max(0,(frame-34)/36))
    pose(frame,q,2*pi*roll,-2*pi*1.10*roll)

scene.frame_start=1
scene.frame_end=73
scene.render.fps=24
for f,n in [(1,'REST'),(9,'CURL'),(32,'BALL'),(34,'ROLL'),(70,'FULL TURN')]:
    scene.timeline_markers.new(n,frame=f)
scene.frame_set(1)
def aim(o,p):
    o.rotation_euler=(Vector(p)-o.location).to_track_quat('-Z','Y').to_euler()
def light(n,pos,power,size):
    bpy.ops.object.light_add(type='AREA',location=pos)
    o=move(bpy.context.object,studio)
    o.name=n
    o.data.energy=power
    o.data.shape='DISK'
    o.data.size=size
    aim(o,(0,0,1))
light("Softbox",(-3,-4,6),510,4)
light("Fill",(4,-3,3),250,3)
light("Rim",(2,4,5),640,3)
bpy.ops.mesh.primitive_plane_add(size=200)
floor=move(bpy.context.object,studio)
floor.name="Studio sand"
floor.data.materials.append(mat("Parchment",(.48,.41,.29),.85))
bpy.ops.object.camera_add(location=(3.8,-4.9,3.48))
cam=move(bpy.context.object,studio)
aim(cam,(0,-.10,.86))
cam.data.type='ORTHO'
cam.data.ortho_scale=4.7
scene.camera=cam
# Track rolling travel in preview camera only.
for f in (1,34,70,73):
    scene.frame_set(f)
    cam.location.y=-4.9+root.location.y
    cam.keyframe_insert(data_path='location',frame=f)
scene.frame_set(1)
scene.world=bpy.data.worlds.new("Warm studio")
scene.world.color=(.28,.28,.28)
scene.render.engine='CYCLES'
scene.cycles.samples=32
scene.cycles.use_denoising=True
scene.render.resolution_x=740
scene.render.resolution_y=640
scene.render.resolution_percentage=100
bpy.ops.object.select_all(action='DESELECT')
bpy.context.view_layer.objects.active=root
root.select_set(True)
for area in bpy.context.screen.areas:
    if area.type=='VIEW_3D':
        area.spaces.active.region_3d.view_perspective='CAMERA'
scene.render.image_settings.file_format='PNG'
bpy.context.preferences.filepaths.save_version=0
bpy.ops.wm.save_as_mainfile(filepath=str(D/'JadePillbug.blend'))
for f,label in [] if "--geometry-only" in __import__("sys").argv else [(1,'Walking'),(23,'Curling'),(32,'Curled')]:
    scene.frame_set(f)
    scene.render.filepath=str(D/(label+'.png'))
    bpy.ops.render.render(write_still=True)

if "--geometry-only" not in __import__("sys").argv:
    scene.frame_set(1)
    cam.animation_data_clear()
    cam.data.ortho_scale=7.4
    for name,pos in [("Dorsal",(0,-.001,8)),("Profile",(6,-.15,2.05))]:
        cam.location=pos
        aim(cam,(0,-.15,.7))
        scene.render.filepath=str(D/(name+'.png'))
        bpy.ops.render.render(write_still=True)
