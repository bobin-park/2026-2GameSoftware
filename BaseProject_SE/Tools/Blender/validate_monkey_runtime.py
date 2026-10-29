"""Compare exported dual-quaternion skinning against Blender (not game/FPS QA)."""
import bpy, json, struct, os
from pathlib import Path
from mathutils import Matrix, Quaternion, Vector

ROOT = Path(__file__).resolve().parents[2]
ASSET = ROOT/'SimpleGame/Assets/Models/Monkey_v1'
SOURCE = ROOT/json.loads((ASSET/'manifest.json').read_text(encoding='utf-8'))['source']
C = Matrix(((1,0,0,0),(0,0,1,0),(0,-1,0,0),(0,0,0,1)))

def main():
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    rig = bpy.data.objects['Monkey_Rig_v06']
    data = (ASSET/'monkey.sgchar').read_bytes()
    _,_,nb,nv,np,nc,socket,scale,_ = struct.unpack_from('<8s6IfQ',data)
    offset = 44
    def pose():
        nonlocal offset
        v = struct.unpack_from('<10f',data,offset)
        offset += 40
        return Matrix.LocRotScale(Vector(v[:3]),Quaternion((v[6],*v[3:6])),Vector(v[7:]))
    parents,bind,inverse = [],[],[]
    for i in range(nb):
        parent,_ = struct.unpack_from('<i32s',data,offset)
        offset += 36
        parents.append(parent)
        bind.append((bind[parent] if parent >= 0 else Matrix.Identity(4)) @ pose())
        inverse.append(bind[-1].inverted())
    parts = [struct.unpack_from('<3I',data,offset+i*12) for i in range(np)]
    offset += np*12
    vertices = [struct.unpack_from('<8f8B8f',data,offset+i*72) for i in range(nv)]
    offset += nv*72
    clips = []
    for i in range(nc):
        name,frames,fps,speed = struct.unpack_from('<32sIff',data,offset)
        offset += 44
        clips.append((name.decode().rstrip('\0'),frames,[[pose() for b in range(nb)] for f in range(frames)]))
    manifest = json.loads((SOURCE.parent/'manifest.json').read_text(encoding='utf-8'))
    mats = json.loads((ASSET/'manifest.json').read_text(encoding='utf-8'))['materials']
    max_error = 0
    samples = 0
    references = bytearray()
    for clip_index,(name,frames,poses) in enumerate(clips):
        action = bpy.data.actions[next(c['action'] for c in manifest['clips'] if c['name']==name)]
        rig.animation_data.action = action
        rig.animation_data.action_slot = action.slots[0]
        for frame in sorted(set([0,frames//4,frames//2,frames-1])):
            bpy.context.scene.frame_set(frame+1)
            deps = bpy.context.evaluated_depsgraph_get()
            world = []
            for i,p in enumerate(poses[frame]):
                world.append((world[parents[i]] if parents[i]>=0 else Matrix.Identity(4))@p)
            skin = [w@b for w,b in zip(world,inverse)]
            for part,mat in zip(parts,mats):
                obj = bpy.data.objects[mat['object']]
                obj.data.calc_loop_triangles()
                corners = [vi for t in obj.data.loop_triangles for vi in t.vertices]
                evaluated = obj.evaluated_get(deps)
                mesh = evaluated.to_mesh()
                part_error = 0
                for local in range(0,part[1],37):
                    v = vertices[part[0]+local]
                    p = Vector(v[:3])
                    real,dual = Vector((0,0,0,0)),Vector((0,0,0,0))
                    reference = skin[v[8]].to_quaternion()
                    for j,w in zip(v[8:16],v[16:24]):
                        q = skin[j].to_quaternion()
                        t = skin[j].translation
                        d = Quaternion((0,*t)) @ q
                        sign = -1 if real.dot(Vector(q))<0 else 1
                        real += Vector(q)*w*sign
                        dual += Vector(d)*(.5*w*sign)
                    length = real.length
                    real /= length
                    dual /= length
                    q = Quaternion(real)
                    d = Quaternion(dual)
                    t = d @ q.conjugated()
                    actual = q @ p + Vector((t.x,t.y,t.z))*2
                    expected = C @ evaluated.matrix_world @ mesh.vertices[corners[local]].co
                    if local % 3700 == 0:
                        references += struct.pack('<IIf3f',clip_index,part[0]+local,frame/24,*expected)
                    max_error = max(max_error,(actual-expected).length)
                    part_error = max(part_error,(actual-expected).length)
                    samples += 1
                evaluated.to_mesh_clear()
                if part_error > .0002:
                    print('SKIN_DIFFERENCE',name,frame,obj.name,part_error,flush=True)
    assert max_error < .0002, max_error
    report = dict(source=SOURCE.parent.name,samples=samples,max_blender_skin_error=max_error,
                  source_deformation_matches=True,game_runtime_verified=False)
    path = SOURCE.parent/'runtime-validation.json'
    fixtures = ROOT/'Tests/Fixtures'
    fixtures.mkdir(exist_ok=True)
    temporary=fixtures/'monkey-skin-v1.pending'
    temporary.write_bytes(references)
    os.replace(temporary,fixtures/'monkey-skin-v1.bin')
    path.write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
    print('MONKEY_SKIN_REFERENCE_OK',report)

main()
