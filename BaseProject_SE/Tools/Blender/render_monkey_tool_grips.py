"""Review actual C++ grip/torch corrections using Blender source geometry."""
import bpy,json,struct
from pathlib import Path
from mathutils import Matrix,Vector

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'Art/Blender/MonkeyToolGrip_v01'
OUT.mkdir(parents=True,exist_ok=True)
data=(ROOT/'Tests/Validation-Character/tool-grip-review.bin').read_bytes()
count=struct.unpack_from('<I',data)[0]
names=[data[4+i*32:4+(i+1)*32].decode().rstrip('\0') for i in range(count)]
offset=4+count*32
C=Matrix(((1,0,0,0),(0,0,1,0),(0,-1,0,0),(0,0,0,1)))
def matrix():
    global offset
    values=struct.unpack_from('<16f',data,offset)
    offset+=64
    return Matrix([[values[c*4+r] for c in range(4)] for r in range(4)])

for scene_index in range(5):
    label=data[offset:offset+32].decode().rstrip('\0')
    offset+=32
    tool,torch=struct.unpack_from('<2I',data,offset)
    offset+=8
    grip,torch_socket=matrix(),matrix()
    poses=[matrix() for i in range(count)]
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Art/Blender/Monkey3D_Animation_v08/Woodland_Monkey_Animation_v08.blend'))
    scene=bpy.context.scene
    rig=bpy.data.objects['Monkey_Rig_v06']
    rig.animation_data.action=None
    rig['foot_ik_enabled']=0.
    rig['face_expression']=0
    rig['face_blink']=0.
    for bone in rig.pose.bones:
        for constraint in bone.constraints:
            constraint.mute=True
    for name,pose in zip(names,poses):
        rig.pose.bones[name].matrix=C.inverted()@pose
        bpy.context.view_layer.update()
    if tool:
        collection_name='HandTool_'+('Axe' if tool==1 else 'Pickaxe')
        library=ROOT/'Art/Blender/HandTools_v01/Woodland_Hand_Tools_v01.blend'
        anchor=grip@Matrix.Translation((0,-.18,0))
    else:
        collection_name='Torch_Static_Handle_Head'
        library=ROOT/'Art/Blender/Torch_v01/Woodland_Handheld_Torch_v01.blend'
        anchor=torch_socket@Matrix.Translation((0,-.28,0))
    with bpy.data.libraries.load(str(library),link=False) as (source,target):
        target.collections=[collection_name]
    collection=target.collections[0]
    scene.collection.children.link(collection)
    bpy.context.view_layer.update()
    originals={obj.name:obj.matrix_world.copy() for obj in collection.objects}
    for obj in collection.objects:
        if obj.type=='MESH':
            obj.matrix_world=C.inverted()@anchor@C@originals[obj.name]
            obj.hide_render=False
            obj.hide_set(False)
    scene.cycles.samples=12
    scene.render.resolution_x=scene.render.resolution_y=640
    scene.render.resolution_percentage=100
    scene.camera.location=(4,-7,3.6)
    scene.camera.rotation_euler=(Vector((0,0,1.1))-scene.camera.location).to_track_quat('-Z','Y').to_euler()
    scene.camera.data.ortho_scale=3.3
    scene.render.filepath=str(OUT/(label+'.png'))
    bpy.ops.render.render(write_still=True)
    if scene_index==0:
        center=(C.inverted()@grip).translation+Vector((0,0,.08))
        scene.camera.location=center+Vector((1.6,-3,1))
        scene.camera.rotation_euler=(center-scene.camera.location).to_track_quat('-Z','Y').to_euler()
        scene.camera.data.ortho_scale=.82
        scene.render.filepath=str(OUT/'right-palm-closeup.png')
        bpy.ops.render.render(write_still=True)
    if scene_index==4:
        center=(C.inverted()@torch_socket).translation
        scene.camera.location=center+Vector((1.8,-3,1))
        scene.camera.rotation_euler=(center-scene.camera.location).to_track_quat('-Z','Y').to_euler()
        scene.camera.data.ortho_scale=.8
        scene.render.filepath=str(OUT/'tail-wrap-closeup.png')
        bpy.ops.render.render(write_still=True)
print('TOOL_GRIP_REVIEW_OK',flush=True)
