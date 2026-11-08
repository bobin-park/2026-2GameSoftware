"""Review fitted prop geometry on the approved monkey; sources remain unchanged."""
import bpy
import sys
from pathlib import Path
from mathutils import Vector
sys.path.insert(0,str(Path(__file__).resolve().parent))
import craft_prop_common as r
from crafting_prop_fit import fit, is_hood

ROOT=Path(__file__).resolve().parents[2]
OUT=ROOT/'Art/Blender/Crafting_Review_v01'
for key in ['FiberBag_v01','RainCover_v01']:
    bpy.ops.wm.open_mainfile(filepath=str(ROOT/'Art/Blender/Monkey3D_Animation_v08/Woodland_Monkey_Animation_v08.blend'))
    rig=bpy.data.objects['Monkey_Rig_v06']
    rig.animation_data.action=None
    rig.data.pose_position='REST'
    for obj in bpy.data.objects:
        obj.hide_render=not (obj.type=='MESH' and any(m.type=='ARMATURE' and m.object==rig for m in obj.modifiers))
    path=ROOT/'Art/Blender/Resources'/key/(key+'.blend')
    with bpy.data.libraries.load(str(path),link=False) as (src,dst):
        dst.collections=['Model_'+key]
    collection=dst.collections[0]
    bpy.context.scene.collection.children.link(collection)
    for obj in list(collection.objects):
        evaluated=obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh=bpy.data.meshes.new_from_object(evaluated)
        matrix=evaluated.matrix_world.copy()
        for vertex in mesh.vertices:
            p=matrix@vertex.co
            kind='bag-worn' if key=='FiberBag_v01' else 'cover-hood' if is_hood(obj) else 'cover-body'
            vertex.co=fit(kind,p)
        mesh.update()
        fitted=bpy.data.objects.new('Fitted '+obj.name,mesh)
        collection.objects.link(fitted)
        obj.hide_render=True
    r.stage=bpy.data.collections.new('Craft fitting studio')
    bpy.context.scene.collection.children.link(r.stage)
    r.setup_stage()
    scene=bpy.context.scene
    scene.render.engine='CYCLES'
    scene.cycles.samples=24
    scene.cycles.use_denoising=True
    scene.render.resolution_x=scene.render.resolution_y=800
    scene.render.resolution_percentage=100
    scene.render.film_transparent=False
    scene.camera.data.ortho_scale=2.8
    target=Vector((0,0,1.0))
    views=[('front',(1.8,-5,2.5)),('rear',(-1.8,5,2.5))] if key=='RainCover_v01' else [('rear',(-1.8,5,2.5))]
    for suffix,offset in views:
        scene.camera.location=target+Vector(offset)
        scene.camera.rotation_euler=(target-scene.camera.location).to_track_quat('-Z','Y').to_euler()
        scene.render.filepath=str(OUT/(key+'-worn-'+suffix+'.png'))
        bpy.ops.render.render(write_still=True)
print('CRAFT_WEAR_FIT_REVIEW_OK',flush=True)
