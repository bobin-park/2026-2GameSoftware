"""Render the saved v3 source without rebuilding its mesh/weights."""
import bpy
import json
import math
import sys
from pathlib import Path
from mathutils import Vector

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'Art/Blender/Monkey3D_v06'
bpy.ops.wm.open_mainfile(filepath=str(OUT/'Woodland_Monkey_3D_v06.blend'))
scene=bpy.context.scene
rig=bpy.data.objects['Monkey_Rig_v06']
cam=scene.camera
views=[
    ('06_face_detail.png',(2,-6,3.0),(0,-.02,1.654),1.78,'Idle',1),
    ('04_walk_contact.png',(4,-7,3.6),(0,.16,1.15),3.05,'Walk',7),
    ('01_front_quarter.png',(4,-7,3.6),(0,.16,1.15),3.05,'Idle',1),
    ('02_side.png',(7,-.5,3),(0,.16,1.15),3.05,'Idle',1),
    ('03_rear_quarter.png',(-4,7,3.6),(0,.16,1.15),3.05,'Idle',1),
    ('05_walk_opposite.png',(4,-7,3.6),(0,.16,1.15),3.05,'Walk',19),
    ('07_body_detail.png',(3,-7,2.9),(0,-.02,.75),2.10,'Idle',1),
]
if '--draft' in sys.argv:
    scene.cycles.samples=24
    scene.render.resolution_x=scene.render.resolution_y=900
if '--face-only' in sys.argv:views=views[:1]
if '--walk-only' in sys.argv:views=views[1:2]
for name,loc,target,scale,action,frame in views:
    cam.location=loc
    cam.rotation_euler=(Vector(target)-cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.ortho_scale=scale
    rig.animation_data.action=bpy.data.actions['Monkey_v06_'+action]
    scene.frame_set(frame)
    scene.render.filepath=str(OUT/'Renders'/name)
    bpy.ops.render.render(write_still=True)
if not any(flag in sys.argv for flag in ['--face-only','--walk-only']):
    rig.animation_data.action=bpy.data.actions['Monkey_v06_Idle']
    scene.frame_set(1)
    characters=[o for o in bpy.data.objects if o.type=='MESH' and o.modifiers]
    for o in characters:o.hide_render=True
    bone_mat=bpy.data.materials.new('Preview skeleton ivory')
    bone_mat.diffuse_color=(.83,.70,.43,1)
    guide=[]
    def line_between(a,b,radius):
        cu=bpy.data.curves.new('Preview bone','CURVE')
        cu.dimensions='3D'
        cu.bevel_depth=radius
        cu.bevel_resolution=2
        sp=cu.splines.new('POLY')
        sp.points.add(1)
        sp.points[0].co=(*a,1)
        sp.points[1].co=(*b,1)
        ob=bpy.data.objects.new('Preview bone',cu)
        scene.collection.objects.link(ob)
        cu.materials.append(bone_mat)
        guide.append(ob)
    for bone in rig.pose.bones:
        if bone.name.startswith(('root','eye_')):continue
        a,b=rig.matrix_world@bone.head,rig.matrix_world@bone.tail
        digit=bone.name.startswith(('finger_','thumb_','toe_','hallux_'))
        radius=.009 if digit else .018
        line_between(a,b,radius)
        bpy.ops.mesh.primitive_uv_sphere_add(segments=12,ring_count=8,radius=radius*1.55,location=a)
        ob=bpy.context.object
        ob.name='Preview joint'
        ob.data.materials.append(bone_mat)
        guide.append(ob)
    # Wire envelopes only illustrate ribcage/skull volumes, not individual bones.
    for center,scale in [((0,0,1.659),(.535,.385,.49)),((0,.02,.99),(.40,.30,.39)),
                         ((0,.035,.626),(.23,.17,.10))]:
        for axis in range(3):
            pts=[]
            for i in range(49):
                t=i/48*math.tau
                p=Vector(center)
                p[(axis+1)%3]+=scale[(axis+1)%3]*math.cos(t)
                p[(axis+2)%3]+=scale[(axis+2)%3]*math.sin(t)
                pts.append(p)
            for a,b in zip(pts,pts[1:]):line_between(a,b,.007)
    cam.location=(4,-7,3.6)
    cam.rotation_euler=(Vector((0,.16,1.15))-cam.location).to_track_quat('-Z','Y').to_euler()
    cam.data.ortho_scale=3.05
    scene.render.filepath=str(OUT/'Renders/08_joint_layout.png')
    bpy.ops.render.render(write_still=True)
    for ob in guide:bpy.data.objects.remove(ob,do_unlink=True)
    for ob in characters:ob.hide_render=False
    manifest=json.loads((OUT/'manifest.json').read_text(encoding='utf-8'))
    manifest['renders']=8
    manifest['render_resolution']=[scene.render.resolution_x,scene.render.resolution_y]
    manifest['render_samples']=scene.cycles.samples
    manifest['joint_layout']='bone pivots plus schematic volume envelopes, not an anatomical specimen'
    (OUT/'manifest.json').write_text(json.dumps(manifest,indent=2),encoding='utf-8')
print('MONKEY_V06_RENDER_COMPLETE',len(views))
