"""Export the approved monkey with v08 right-hand ToolUse and neutral material bakes.

Run with Blender --background --factory-startup --python-exit-code 1 --python.
The source blend is read only. SGCHAR1 is documented in Docs/Monkey_Runtime_v01.md.
"""
import bpy
import hashlib
import json
import math
import struct
import sys
import os
from pathlib import Path
from mathutils import Matrix

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / 'Art/Blender/Monkey3D_Animation_v08/Woodland_Monkey_Animation_v08.blend'
OUT = ROOT / 'SimpleGame/Assets/Models/Monkey_v1'
C = Matrix(((1,0,0,0),(0,0,1,0),(0,-1,0,0),(0,0,0,1)))

def trs(matrix):
    p, q, s = matrix.decompose()
    assert max(abs(v-1) for v in s) < .00001, ('non-rigid bone', list(s))
    assert max(abs(matrix[r][c] - Matrix.LocRotScale(p,q,s)[r][c]) for r in range(4) for c in range(4)) < .00001
    return struct.pack('<10f', *p, q.x,q.y,q.z,q.w,*s)

def fnv(data):
    result = 14695981039346656037
    for byte in data:
        result = ((result ^ byte) * 1099511628211) & 0xffffffffffffffff
    return result

def main():
    before = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    scene = bpy.context.scene
    rig = bpy.data.objects['Monkey_Rig_v06']
    source_manifest = json.loads((SOURCE.parent/'manifest.json').read_text(encoding='utf-8'))
    objects = sorted([o for o in bpy.data.objects if o.type == 'MESH' and
                      any(m.type == 'ARMATURE' and m.object == rig for m in o.modifiers)], key=lambda o:o.name)
    bones = []
    def visit(b):
        bones.append(b)
        for child in b.children:
            visit(child)
    for bone in rig.data.bones:
        if not bone.parent:
            visit(bone)
    ids = {b.name:i for i,b in enumerate(bones)}
    assert len(bones) <= 96 and len(objects) <= 16
    OUT.mkdir(parents=True,exist_ok=True)
    rig.animation_data.action = None
    rig.data.pose_position = 'REST'
    rig['face_expression'] = 0
    rig['face_blink'] = 0
    rig.update_tag()
    bpy.context.view_layer.update()
    payload = bytearray()
    for b in bones:
        world = C @ rig.matrix_world @ b.matrix_local
        parent = C @ rig.matrix_world @ b.parent.matrix_local if b.parent else Matrix.Identity(4)
        name = b.name.encode('ascii')
        assert len(name) < 32
        payload += struct.pack('<i32s',ids[b.parent.name] if b.parent else -1,name) + trs(parent.inverted() @ world)
    vertices = bytearray()
    parts = []
    for layer,obj in enumerate(objects):
        assert len(obj.data.materials) == 1
        mesh = obj.data
        mesh.calc_loop_triangles()
        normal_matrix = (C @ obj.matrix_world).to_3x3().inverted().transposed()
        weights = []
        for v in mesh.vertices:
            pairs = [(ids[obj.vertex_groups[g.group].name],g.weight) for g in v.groups
                     if obj.vertex_groups[g.group].name in ids and g.weight > 0]
            # Preserve Blender's vertex-group accumulation order for DQ hemisphere selection.
            assert 1 <= len(pairs) <= 8
            total = sum(w for _,w in pairs)
            pairs = [(j,w/total) for j,w in pairs] + [(0,0)]*(8-len(pairs))
            weights.append(pairs)
        start = len(vertices)//72
        for tri in mesh.loop_triangles:
            for li in tri.loops:
                loop = mesh.loops[li]
                vi = loop.vertex_index
                p = C @ obj.matrix_world @ mesh.vertices[vi].co
                n = (normal_matrix @ mesh.corner_normals[li].vector).normalized()
                uv = mesh.uv_layers.active.data[li].uv
                pairs = weights[vi]
                vertices += struct.pack('<8f8B8f',*p,*n,*uv,*(j for j,_ in pairs),*(w for _,w in pairs))
        parts.append((start,len(vertices)//72-start,layer))
    for part in parts:
        payload += struct.pack('<3I',*part)
    payload += vertices
    rig.data.pose_position = 'POSE'
    clips = []
    for clip_name in ('Idle','Walk','Run','Harvest','ToolUse','Hit','Death'):
        spec = next(c for c in source_manifest['clips'] if c['name'] == clip_name)
        action = bpy.data.actions[spec['action']]
        rig.animation_data.action = action
        if action.slots:
            rig.animation_data.action_slot = action.slots[0]
        count = spec['end']-spec['start']+1
        # Game-space reference speeds preserve the approved cadence at the current movement settings.
        # Exact stride/ground-contact warping is deliberately not baked into the approved action.
        speed = {'Walk':5.,'Run':6.5}.get(spec['name'],0.)
        payload += struct.pack('<32sIff',spec['name'].encode(),count,24.,speed)
        for frame in range(spec['start'],spec['end']+1):
            scene.frame_set(frame)
            deps = bpy.context.evaluated_depsgraph_get()
            evaluated = rig.evaluated_get(deps)
            world_mats = [C @ evaluated.matrix_world @ evaluated.pose.bones[b.name].matrix for b in bones]
            for b,world in zip(bones,world_mats):
                parent = world_mats[ids[b.parent.name]] if b.parent else Matrix.Identity(4)
                payload += trs(parent.inverted() @ world)
        clips.append(dict(name=spec['name'],frames=count,fps=24,reference_speed=speed))
    header = struct.pack('<8s6IfQ',b'SGCHAR1\0',1,len(bones),len(vertices)//72,len(parts),len(clips),ids['tail_grip'],1.4,fnv(payload))
    temporary=OUT/'monkey.sgchar.pending'
    temporary.write_bytes(header+payload)
    os.replace(temporary,OUT/'monkey.sgchar')

    # Bake only color, not studio lighting. Existing UVs and skin weights stay unchanged.
    rig.animation_data.action = None
    rig.data.pose_position = 'REST'
    rig['face_expression'] = 0
    rig['face_blink'] = 0
    rig.update_tag()
    scene.render.engine = 'CYCLES'
    scene.cycles.samples = 1
    scene.render.bake.margin = 12
    scene.render.bake.use_clear = True
    scene.render.bake.use_selected_to_active = False
    for obj in objects:
        obj.hide_set(False)
        obj.hide_render = False
    mesh_only='--mesh-only' in sys.argv
    if mesh_only:
        assert all((OUT/f'color-{i}.png').is_file() for i in range(len(objects)))
    for layer,obj in ([] if mesh_only else enumerate(objects)):
        bpy.ops.object.select_all(action='DESELECT')
        obj.select_set(True)
        bpy.context.view_layer.objects.active = obj
        mat = obj.data.materials[0].copy()
        obj.data.materials[0] = mat
        nodes,links = mat.node_tree.nodes,mat.node_tree.links
        bsdf = next(n for n in nodes if n.type == 'BSDF_PRINCIPLED')
        output = next(n for n in nodes if n.type == 'OUTPUT_MATERIAL' and n.is_active_output)
        emission = nodes.new('ShaderNodeEmission')
        color = bsdf.inputs['Base Color']
        if color.is_linked:
            links.new(color.links[0].from_socket,emission.inputs[0])
        else:
            emission.inputs[0].default_value = color.default_value
        links.new(emission.outputs[0],output.inputs['Surface'])
        size = 2048 if obj.name in ('Simple rounded A head','Unified sculpted body') else 512
        image = bpy.data.images.new('Runtime_'+str(layer),size,size,alpha=False)
        target = nodes.new('ShaderNodeTexImage')
        target.image = image
        nodes.active = target
        bpy.context.view_layer.update()
        bpy.ops.object.bake(type='EMIT')
        image.filepath_raw = str(OUT/f'color-{layer}.pending.png')
        image.file_format = 'PNG'
        image.save()
        os.replace(image.filepath_raw,OUT/f'color-{layer}.png')
        print('BAKED',layer,obj.name,flush=True)
    assert hashlib.sha256(SOURCE.read_bytes()).hexdigest() == before
    manifest = dict(source=str(SOURCE.relative_to(ROOT)),source_sha256=before,
                    bones=len(bones),vertices=len(vertices)//72,triangles=len(vertices)//216,
                    influences=8,model_scale=1.4,clips=clips,
                    materials=[dict(layer=i,object=o.name,file=f'color-{i}.png') for i,o in enumerate(objects)],
                    coordinate_system='Y up, +Z forward; Blender (x,y,z) -> (x,z,-y)',
                    texture_mode='retained approved neutral UV maps' if mesh_only else 'neutral emission bake',
                    texture_sha256=[hashlib.sha256((OUT/f'color-{i}.png').read_bytes()).hexdigest() for i in range(len(objects))],
                    runtime_verified=False)
    (OUT/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n',encoding='utf-8')
    print('MONKEY_RUNTIME_EXPORT_OK',flush=True)

if __name__ == '__main__':
    main()
