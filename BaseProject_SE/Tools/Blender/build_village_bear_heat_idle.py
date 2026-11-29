import bpy
import sys
from math import cos, sin, pi
from mathutils import Vector
from pathlib import Path

root = Path(__file__).resolve().parents[2] / "Art/Blender"
args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
species = args[0] if args else "bear"
settings = {
    "bear": ("VillageBear", root / "VillageBear_Bare_v31/VillageBear_Bare_v31.blend",
             "Continuous bear body", .47, .93, 1.52, 2.15, .345, 3.14),
    "meerkat": ("VillageMeerkat", root / "VillageMeerkat_v22/VillageMeerkat_v22.blend",
                "Meerkat body", .29, .65, 1.41, 2.0, .26, 2.85),
    "rabbit": ("WhiteRabbit", Path("C:/2026-2GameSoftware/2026-2GSG/BaseProject_SE/Art/Blender/WhiteRabbit_v21/WhiteRabbit_v21.blend"),
               "Rabbit | continuous biped body", .39, .79, 1.61, 2.36, .35, 3.85),
}
prefix, source, body_name, shoulder, elbow, arm_height, face_height, temple, framing = settings[species]
out = root / (prefix + "_HeatIdle_v01")
out.mkdir(exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(source))
scene = bpy.context.scene
body = bpy.data.objects[body_name]
scene.render.fps = 24
scene.frame_start = 1
scene.frame_end = 96

def smooth(t):
    t = max(0.0, min(1.0, t))
    return t*t*(3-2*t)

# Bend the continuous T-pose mesh with articulated shoulder and elbow rotations.
def arm_pose(point, fan):
    x, y, z = point
    side = 1 if x >= 0 else -1
    if abs(x) < shoulder-.04 or abs(z-arm_height) > .37:
        return point.copy()
    ax = abs(x)
    angle = (-1.03 + .46*fan) if side > 0 else -1.20
    bend = (.28 + .62*fan) if side > 0 else .20
    a = ax - shoulder
    upper = min(a, elbow - shoulder)
    lower = max(0, a - upper)
    new_x = shoulder + upper*cos(angle) + lower*cos(angle + bend)
    new_z = arm_height + upper*sin(angle) + lower*sin(angle + bend)
    twist = angle + bend*smooth((ax-elbow+.10)/.20)
    new_x -= (z-arm_height)*sin(twist)
    new_z += (z-arm_height)*cos(twist)
    weight = smooth((ax-shoulder+.04)/.20) * smooth((.37-abs(z-arm_height))/.18)
    return point.lerp(Vector((side*new_x, y-.13*fan*smooth((ax-.7)/.55) if side > 0 else y, new_z)), weight)

world = body.matrix_world.copy()
local = world.inverted()
basis = body.shape_key_add(name="T pose")
rest = body.shape_key_add(name="Heat idle arms")
fan = body.shape_key_add(name="Fan stroke")
breath = body.shape_key_add(name="Heavy breath")
for index, vertex in enumerate(basis.data):
    p = world @ vertex.co
    relaxed = arm_pose(p, 0)
    raised = arm_pose(p, 1)
    rest.data[index].co = local @ relaxed
    fan.data[index].co = local @ (p + raised - relaxed)
    pulse = smooth((p.z-.79)/.39) * smooth((1.74-p.z)/.26) * smooth((.58-abs(p.x))/.24)
    breath.data[index].co = local @ (p + Vector((p.x*.045*pulse, -.037*pulse, .014*pulse)))
attached_fans = []
for pad in (obj for obj in scene.objects if obj.type == 'MESH' and obj.name.startswith("Palm pad")):
    transform = pad.matrix_world.copy()
    inverse = transform.inverted()
    pad_basis = pad.shape_key_add(name="T pose")
    pad_rest = pad.shape_key_add(name="Heat idle arms")
    pad_fan = pad.shape_key_add(name="Fan stroke")
    for index, vertex in enumerate(pad_basis.data):
        p = transform @ vertex.co
        relaxed = arm_pose(p, 0)
        pad_rest.data[index].co = inverse @ relaxed
        pad_fan.data[index].co = inverse @ (p + arm_pose(p, 1) - relaxed)
    pad_rest.value = 1
    attached_fans.append(pad_fan)

def material(name, color, roughness):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1)
    shader = mat.node_tree.nodes["Principled BSDF"]
    shader.inputs["Base Color"].default_value = (*color, 1)
    shader.inputs["Roughness"].default_value = roughness
    return mat

def oval(name, position, scale, mat):
    bpy.ops.mesh.primitive_uv_sphere_add(segments=24, ring_count=16, location=position)
    obj = bpy.context.object
    obj.name = name
    obj.scale = scale
    obj.data.materials.append(mat)
    for poly in obj.data.polygons:
        poly.use_smooth = True
    return obj

eyes = [obj for obj in scene.objects if obj.name.split('.')[0] in ("Eye", "Black eye")]
brows = [obj for obj in scene.objects if obj.name.split('.')[0] == "Brow"]
glints = [obj for obj in scene.objects if obj.name.split('.')[0] == "Catchlight"]
claws = [(obj, obj.location.copy(), obj.rotation_euler.copy()) for obj in scene.objects
         if obj.name.startswith(("Fore claw", "Finger claw"))]
for obj in scene.objects:
    if obj.name.startswith(("Tapered smile", "Nose to mouth", "Mouth crease", "Soft lip", "Philtrum")):
        obj.hide_render = True
        obj.hide_viewport = True

mouth_mat = material("Panting mouth shadow", (.036,.009,.006), .72)
tongue_mat = material("Muted tongue", (.30,.075,.061), .62)
from mathutils.bvhtree import BVHTree
surface = BVHTree.FromObject(body, bpy.context.evaluated_depsgraph_get())
inward = (local.to_3x3() @ Vector((0, 1, 0))).normalized()

def face_depth(x, z):
    hit, _, _, _ = surface.ray_cast(local @ Vector((x, -1.5, z)), inward, 2)
    return (world @ hit).y if hit is not None else None

mouth_z = {"bear": 1.952, "meerkat": 1.79, "rabbit": 2.03}[species]
mouth_y = face_depth(0, mouth_z)
mouth = oval("Panting mouth", (0,mouth_y-.010,mouth_z), (.074,.024,.028), mouth_mat)
tongue = oval("Tongue", (0,mouth_y-.029,mouth_z-.011), (.040,.011,.012), tongue_mat)
rest.value = 1
eye_bases = {obj.name: obj.scale.copy() for obj in eyes + glints}
brow_bases = {obj.name: (obj.location.copy(), obj.rotation_euler.copy()) for obj in brows}
water = material("Cool sweat droplets", (.14,.53,.76), .18)
water.node_tree.nodes["Principled BSDF"].inputs["Coat Weight"].default_value = .5
drops = []
for i in range(3):
    obj = oval(f"Sweat drop {i+1}", (0,0,0), (1,1,1), water)
    for vertex in obj.data.vertices:
        width = 1-.46*max(0, vertex.co.z)
        vertex.co.x *= width
        vertex.co.y *= width
    drops.append(obj)

def key(obj, frame, *paths):
    for path in paths:
        obj.keyframe_insert(data_path=path, frame=frame)

for index in range(97):
    frame = index+1
    cycle = 2*pi*index/96
    fan_value = (.5-.5*cos(4*cycle)) * (.74+.26*cos(cycle))
    pant = .5-.5*cos(6*cycle)
    fan.value = fan_value
    breath.value = pant
    key(fan, frame, "value")
    for pad_fan in attached_fans:
        pad_fan.value = fan_value
        key(pad_fan, frame, "value")
    key(breath, frame, "value")
    for obj, origin, rotation in claws:
        obj.location = arm_pose(origin, 0).lerp(arm_pose(origin, 1), fan_value)
        angle = (-1.03 + .46*fan_value + .28 + .62*fan_value) if origin.x > 0 else -1.0
        obj.rotation_euler.y = rotation.y - (1 if origin.x > 0 else -1)*angle
        key(obj, frame, "location", "rotation_euler")
    blink = max(exp for exp in (max(0,1-abs(index-23)/3), max(0,1-abs(index-70)/3)))
    for obj in eyes + glints:
        obj.scale.z = eye_bases[obj.name].z*(.76-.65*blink)
        key(obj, frame, "scale")
    for obj in brows:
        location, rotation = brow_bases[obj.name]
        side = 1 if location.x > 0 else -1
        obj.location.z = location.z - .024 + .010*pant
        obj.rotation_euler.y = rotation.y + side*.24
        key(obj, frame, "location", "rotation_euler")
    mouth.scale.z = .018 + .028*pant
    tongue.scale.z = .005 + .013*pant
    tongue.location.z = mouth_z - .003 - .017*pant
    key(mouth, frame, "scale")
    key(tongue, frame, "scale", "location")
    for i, obj in enumerate(drops):
        phase = ((index+i*32)%96)/96
        t = min(1, phase/.35)
        fade = smooth(t/.12) * smooth((1-t)/.24)
        x = -temple + .037*t
        z = face_height + .18 - .38*t*t
        depth = face_depth(x, z)
        if depth is None:
            fade = 0
        obj.location = (x, (depth if depth is not None else 0)-.016, z)
        obj.scale = tuple(fade*v for v in (.031,.023,.052))
        key(obj, frame, "location", "scale")

# Save a reusable animated Blender scene and two rendered checkpoints.
camera = scene.camera
target = Vector((0,0,framing*.44))
camera.location = (2.4,-7,2.78)
camera.rotation_euler = (target-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.ortho_scale = framing
scene.cycles.samples = 24
scene.frame_set(13)
scene.render.filepath = str(out / (prefix + "_heat_fan.png"))
bpy.context.preferences.filepaths.save_version = 0
bpy.ops.wm.save_as_mainfile(filepath=str(out / (prefix + "_HeatIdle_v01.blend")))
bpy.ops.render.render(write_still=True)
scene.frame_set(12)
target = Vector((0,-.22,face_height))
camera.location = target + Vector((-.55,-3,.18))
camera.rotation_euler = (target-camera.location).to_track_quat('-Z','Y').to_euler()
camera.data.ortho_scale = 1.35 if species == "rabbit" else 1.15
scene.render.filepath = str(out / (prefix + "_heat_expression.png"))
bpy.ops.render.render(write_still=True)
