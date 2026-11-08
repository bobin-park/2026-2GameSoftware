"""Shared native Blender primitives and review stage for independent crafting props."""
import bpy
import json
import math
from pathlib import Path
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
model = None
stage = None
palette = {}


def material(name, color, weave=False, roughness=.78):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1)
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    links = mat.node_tree.links
    shader = nodes['Principled BSDF']
    shader.inputs['Roughness'].default_value = roughness
    noise = nodes.new('ShaderNodeTexNoise')
    noise.inputs['Scale'].default_value = 28
    noise.inputs['Detail'].default_value = 3
    ramp = nodes.new('ShaderNodeValToRGB')
    ramp.color_ramp.elements[0].color = tuple(c*.76 for c in color)+(1,)
    ramp.color_ramp.elements[1].color = tuple(min(1,c*1.18) for c in color)+(1,)
    links.new(noise.outputs['Fac'],ramp.inputs[0])
    links.new(ramp.outputs[0],shader.inputs['Base Color'])
    height = noise.outputs['Fac']
    if weave:
        waves=[]
        for direction in ['X','Z']:
            wave=nodes.new('ShaderNodeTexWave')
            wave.bands_direction=direction
            wave.inputs['Scale'].default_value=70
            wave.inputs['Distortion'].default_value=.8
            waves.append(wave)
        multiply=nodes.new('ShaderNodeMath')
        multiply.operation='MULTIPLY'
        links.new(waves[0].outputs['Fac'],multiply.inputs[0])
        links.new(waves[1].outputs['Fac'],multiply.inputs[1])
        height=multiply.outputs[0]
    bump=nodes.new('ShaderNodeBump')
    bump.inputs['Strength'].default_value=.20 if weave else .12
    bump.inputs['Distance'].default_value=.008
    links.new(height,bump.inputs['Height'])
    links.new(bump.outputs[0],shader.inputs['Normal'])
    return mat


def start(key):
    global model, stage, palette
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene=bpy.context.scene
    scene.render.engine='CYCLES'
    scene.cycles.samples=32
    scene.cycles.use_denoising=True
    scene.view_settings.view_transform='AgX'
    scene.view_settings.look='AgX - Medium High Contrast'
    scene.view_settings.exposure=-.4
    scene.render.resolution_x=scene.render.resolution_y=900
    scene.render.resolution_percentage=100
    model=bpy.data.collections.new('Model_'+key)
    stage=bpy.data.collections.new('Presentation_NOT_EXPORT')
    scene.collection.children.link(model)
    scene.collection.children.link(stage)
    palette=dict(rope=material('Golden twisted plant fibre',(.42,.28,.10),True),
                 cloth=material('Warm woven flax',(.37,.29,.14),True),
                 trim=material('Dark sewn edging',(.14,.09,.033),True),
                 green=material('Olive waxed fabric',(.16,.23,.085),True,.61),
                 thread=material('Pale flax stitching',(.58,.46,.25)),
                 wood=material('Warm brown woodland timber',(.19,.085,.028)),
                 woodlight=material('Worn exposed wood',(.38,.22,.09)),
                 clay=material('Fired terracotta',(.39,.16,.075),False,.7),
                 soot=material('Dark fired pot base',(.16,.075,.035)),
                 food=material('Dried banana ochre',(.57,.36,.10)),
                 kelp=material('Dry olive seaweed',(.14,.20,.055)))


def mesh(name, vertices, faces, mat, smooth=True):
    data=bpy.data.meshes.new(name)
    data.from_pydata(vertices,[],faces)
    data.materials.append(mat)
    uv=data.uv_layers.new(name='UVMap')
    zs=[v[2] for v in vertices]
    span=max(.001,max(zs)-min(zs))
    for polygon in data.polygons:
        polygon.use_smooth=smooth
        for loop in polygon.loop_indices:
            p=data.vertices[data.loops[loop].vertex_index].co
            uv.data[loop].uv=(math.atan2(p.y,p.x)/math.tau+.5,(p.z-min(zs))/span)
    obj=bpy.data.objects.new(name,data)
    model.objects.link(obj)
    return obj


def tube(name, points, radius, mat, sides=10):
    radii=radius if isinstance(radius,list) else [radius]*len(points)
    vertices=[]
    for i,p in enumerate(points):
        tangent=Vector(points[min(i+1,len(points)-1)])-Vector(points[max(0,i-1)])
        if tangent.length<1e-7:
            tangent=Vector((0,0,1))
        tangent.normalize()
        normal=tangent.cross(Vector((0,0,1)))
        if normal.length<.01:
            normal=tangent.cross(Vector((0,1,0)))
        normal.normalize()
        other=tangent.cross(normal)
        for j in range(sides):
            angle=j*math.tau/sides
            vertices.append(Vector(p)+radii[i]*(normal*math.cos(angle)+other*math.sin(angle)))
    faces=[]
    for i in range(len(points)-1):
        for j in range(sides):
            a=i*sides+j
            b=i*sides+(j+1)%sides
            faces.append((a,b,b+sides,a+sides))
    faces += [tuple(reversed(range(sides))),tuple((len(points)-1)*sides+j for j in range(sides))]
    return mesh(name,vertices,faces,mat)


def ring(name, center, radii, mat, thickness=.014, plane='XY'):
    points=[]
    for i in range(81):
        a=i*math.tau/80
        x,y=radii[0]*math.cos(a),radii[1]*math.sin(a)
        offset=(x,y,0) if plane=='XY' else (x,0,y) if plane=='XZ' else (0,x,y)
        points.append(Vector(center)+Vector(offset))
    return tube(name,points,thickness,mat,8)


def ell(name, position, scale, mat):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24,ring_count=16,location=position)
    obj=bpy.context.object
    for collection in list(obj.users_collection):
        collection.objects.unlink(obj)
    model.objects.link(obj)
    obj.name=name
    obj.scale=scale
    obj.data.materials.append(mat)
    for polygon in obj.data.polygons:
        polygon.use_smooth=True
    return obj


def lathe(name, profile, mat, sides=64):
    vertices=[]
    for radius,z in profile:
        for i in range(sides):
            a=i*math.tau/sides
            r=radius*(1+.009*math.sin(a*5))
            vertices.append((r*math.cos(a),r*math.sin(a),z))
    faces=[]
    for row in range(len(profile)-1):
        for j in range(sides):
            a=row*sides+j
            b=row*sides+(j+1)%sides
            faces.append((a,b,b+sides,a+sides))
    faces += [tuple(reversed(range(sides))),tuple((len(profile)-1)*sides+j for j in range(sides))]
    return mesh(name,vertices,faces,mat)


def setup_stage():
    scene=bpy.context.scene
    floor=material('Warm parchment review backdrop',(.34,.32,.27))
    bpy.ops.mesh.primitive_plane_add(size=200,location=(0,0,-.015))
    ground=bpy.context.object
    for collection in list(ground.users_collection):
        collection.objects.unlink(ground)
    stage.objects.link(ground)
    ground.name='Review floor NOT EXPORT'
    ground.data.materials.append(floor)
    world=bpy.data.worlds.new('Woodland studio')
    world.use_nodes=True
    world.node_tree.nodes['Background'].inputs[0].default_value=(.75,.80,.9,1)
    world.node_tree.nodes['Background'].inputs[1].default_value=.35
    scene.world=world
    for name,power,pos,color,size in [('Warm key',700,(-3,-4,6),(1,.87,.7),5),
                                      ('Cool fill',450,(4,-1,4),(.8,.88,1),4),
                                      ('Soft rim',800,(0,4,5),(1,.92,.78),4)]:
        data=bpy.data.lights.new(name,'AREA')
        data.energy=power
        data.color=color
        data.size=size
        obj=bpy.data.objects.new(name,data)
        stage.objects.link(obj)
        obj.location=pos
        obj.rotation_euler=(Vector((0,0,.5))-obj.location).to_track_quat('-Z','Y').to_euler()
    data=bpy.data.cameras.new('Review orthographic camera')
    camera=bpy.data.objects.new('Review orthographic camera',data)
    stage.objects.link(camera)
    scene.camera=camera
    data.type='ORTHO'


def finish(key,label,extra_views=False,state_views=False):
    setup_stage()
    scene=bpy.context.scene
    bpy.context.view_layer.update()
    points=[obj.matrix_world@Vector(corner) for obj in model.objects for corner in obj.bound_box]
    low=Vector([min(p[i] for p in points) for i in range(3)])
    high=Vector([max(p[i] for p in points) for i in range(3)])
    for obj in model.objects:
        obj.location.z-=low.z
    target=Vector((0,0,(high.z-low.z)/2))
    size=max(high-low)
    scene.camera.data.ortho_scale=max(1.65,size*1.65)
    def view(offset):
        scene.camera.location=target+Vector(offset)
        scene.camera.rotation_euler=(target-scene.camera.location).to_track_quat('-Z','Y').to_euler()
    view((1.5,-4,3))
    directory=ROOT/'Art/Blender/Resources'/key
    directory.mkdir(parents=True,exist_ok=True)
    scene['scope']='Crafting resource visual review; not applied to game'
    scene['resource_id']=key
    path=directory/(key+'.blend')
    bpy.ops.wm.save_as_mainfile(filepath=str(path))
    scene.render.filepath=str(directory/'preview.png')
    bpy.ops.render.render(write_still=True)
    if extra_views:
        view((-1.5,4,2.3))
        scene.render.filepath=str(directory/'rear.png')
        bpy.ops.render.render(write_still=True)
    if state_views:
        for obj in model.objects:
            if obj.get('visibility_state') == 'drying_or_ready':
                obj.hide_render = True
        scene.render.filepath = str(directory/'empty.png')
        bpy.ops.render.render(write_still=True)
    bpy.ops.wm.open_mainfile(filepath=str(path))
    objects=bpy.data.collections['Model_'+key].objects
    triangles=0
    for obj in objects:
        evaluated=obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        data=evaluated.to_mesh()
        assert all(math.isfinite(c) for v in data.vertices for c in v.co)
        assert len(data.materials)>0 and data.uv_layers.active
        data.calc_loop_triangles()
        triangles+=len(data.loop_triangles)
        evaluated.to_mesh_clear()
    manifest=dict(resource=key,label=label,objects=len(objects),triangles=triangles,
                  source_reopened=True,game_applied=False,
                  material_scope='Native procedural colour, roughness and bump; baking/export later')
    (directory/'manifest.json').write_text(json.dumps(manifest,indent=2,ensure_ascii=False)+'\n',encoding='utf-8')
    (directory/'README.md').write_text('# '+label+' 외형 검토\n\n'+
        '이 폴더는 해당 리소스 하나의 Blender 원본과 검토 렌더다. 게임 적용 전 외형 확인 단계다.\n'+
        'Model_'+key+'는 본체, Presentation_NOT_EXPORT는 검토용 바닥·조명·카메라다.\n'+
        '절차 재질의 색·거칠기·범프를 구성했다. 게임용 감량·베이크·아이콘·동작 연결은 승인 후 진행한다.\n'+
        '원본 재개방·메시 유한 좌표·UV·재질을 검사했다. 게임 실행/성능 검증은 수행하지 않았다.\n',encoding='utf-8')
    print('CRAFT_PROP_NATIVE_OK',key,triangles,flush=True)
