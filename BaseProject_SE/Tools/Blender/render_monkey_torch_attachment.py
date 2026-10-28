"""Authoring-space attachment review using the same socket axes as the runtime; not a game capture."""
import bpy
from pathlib import Path
from mathutils import Matrix, Vector

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'Art/Blender/MonkeyRuntime_v02'
OUT.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Art/Blender/Monkey3D_Animation_v07/Woodland_Monkey_Animation_v07.blend'))
rig=bpy.data.objects['Monkey_Rig_v06']
scene=bpy.context.scene
with bpy.data.libraries.load(str(ROOT/'Art/Blender/Torch_v01/Woodland_Handheld_Torch_v01.blend'),link=False) as (source,target):
    target.collections=['Torch_Static_Handle_Head']
collection=target.collections[0]
scene.collection.children.link(collection)
objects=[o for o in collection.objects if o.type=='MESH']
original={o.name:o.matrix_world.copy() for o in objects}
C=Matrix(((1,0,0,0),(0,0,1,0),(0,-1,0,0),(0,0,0,1)))
scene.cycles.samples=12
scene.render.resolution_x=scene.render.resolution_y=640
scene.render.resolution_percentage=100
scene.camera.location=(4,-7,3.6)
scene.camera.rotation_euler=(Vector((0,0,1.2))-scene.camera.location).to_track_quat('-Z','Y').to_euler()
scene.camera.data.ortho_scale=3.4
for label,action,frame in [('idle','Monkey_Anim_v06_Idle',1),('run','Monkey_Anim_v07_Run',6)]:
    rig.animation_data.action=bpy.data.actions[action]
    scene.frame_set(frame)
    socket=rig.matrix_world@rig.pose.bones['tail_grip'].matrix
    # Source grip is Z=.28; runtime mesh normalizes its bottom by .00103413.
    for obj in objects:
        obj.hide_render=False
        obj.hide_set(False)
        obj.matrix_world=socket@Matrix.Translation((0,-.28,0))@C@original[obj.name]
    scene.render.filepath=str(OUT/(label+'-torch-source.png'))
    bpy.ops.render.render(write_still=True)
