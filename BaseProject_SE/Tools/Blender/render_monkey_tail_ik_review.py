"""Render the actual C++ corrected bone matrices in Blender; no game/FPS verification."""
import bpy
import struct
from pathlib import Path
from mathutils import Matrix,Vector

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'Art/Blender/MonkeyTailIK_v01'
OUT.mkdir(parents=True,exist_ok=True)
data=(ROOT/'Tests/Validation-Character/tail-review.bin').read_bytes()
count=struct.unpack_from('<I',data)[0]
names=[data[4+i*32:4+(i+1)*32].decode().rstrip('\0') for i in range(count)]
offset=4+count*32
C=Matrix(((1,0,0,0),(0,0,1,0),(0,-1,0,0),(0,0,0,1)))
for label in ('near-back','near-front','reach-limit'):
    target=struct.unpack_from('<3f',data,offset)
    offset+=12
    matrices=[]
    for i in range(count):
        values=struct.unpack_from('<16f',data,offset)
        offset+=64
        matrices.append(Matrix([[values[c*4+r] for c in range(4)] for r in range(4)]))
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Art/Blender/Monkey3D_Animation_v07/Woodland_Monkey_Animation_v07.blend'))
    scene=bpy.context.scene
    rig=bpy.data.objects['Monkey_Rig_v06']
    rig.animation_data.action=None
    rig['foot_ik_enabled']=0.
    rig['face_expression']=0
    rig['face_blink']=0.
    for bone in rig.pose.bones:
        for constraint in bone.constraints:
            constraint.mute=True
    for name,matrix in zip(names,matrices):
        rig.pose.bones[name].matrix=C.inverted()@matrix
        bpy.context.view_layer.update()
    bpy.context.view_layer.update()
    if label!='reach-limit':
        p=C.inverted()@Vector(tuple(v/1.4 for v in target))
        bpy.ops.mesh.primitive_uv_sphere_add(segments=16,ring_count=8,radius=.045,location=p)
        marker=bpy.context.object
        mat=bpy.data.materials.new('Reach target green')
        mat.diffuse_color=(.05,.7,.1,1)
        marker.data.materials.append(mat)
    scene.cycles.samples=12
    scene.render.resolution_x=scene.render.resolution_y=640
    scene.render.resolution_percentage=100
    scene.camera.location=(4,-7,3.6)
    scene.camera.rotation_euler=(Vector((0,0,1.1))-scene.camera.location).to_track_quat('-Z','Y').to_euler()
    scene.camera.data.ortho_scale=3.2
    scene.render.filepath=str(OUT/(label+'.png'))
    bpy.ops.render.render(write_still=True)
