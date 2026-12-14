"""Render the native IK sampler output as playable monitoring frames."""
from pathlib import Path
import struct
import sys

import bpy
import numpy as np
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from render_monitor_animations import MODELS, ROOT, TEMP, frame, save_atlas, setup

VERTEX = np.dtype([
    ("position", "<f4", 3), ("uv", "<f4", 2), ("joints", "u1", 8),
    ("weights", "<f4", 8), ("material", "<u4"),
])


def to_blender(points):
    result = points[..., [0, 2, 1]].copy()
    result[..., 1] *= -1
    return result


def solid_model(name):
    data = (MODELS / (name + ".sgmesh")).read_bytes()
    magic, _, stride, count, length, _ = struct.unpack_from("<8sIIIIQ", data)
    assert magic == b"SGMESH1\0" and count % 3 == 0 and length == len(data) - 32
    rows = np.frombuffer(data, dtype="<f4", offset=32).reshape(count, stride // 4)
    return make_mesh(name, to_blender(rows[:, :3]), rows[:, 6:9], "color_srgb")


def make_mesh(name, points, pigment, color_property):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points.tolist(), [], [(i, i + 1, i + 2) for i in range(0, len(points), 3)])
    colors = mesh.color_attributes.new(name="Pigment", type="BYTE_COLOR", domain="CORNER")
    rgba = np.ones((len(points), 4), dtype=np.float32)
    rgba[:, :3] = np.clip(pigment, 0, 1)
    colors.data.foreach_set(color_property, rgba.ravel())
    mesh.color_attributes.active_color = colors
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    return obj


def setup_camera(eye, center, scale):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    setup(scene, "VERTEX")
    bpy.ops.object.camera_add()
    camera = bpy.context.object
    camera.data.type = "ORTHO"
    camera.location = eye
    camera.rotation_euler = (Vector(center) - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.ortho_scale = scale
    scene.camera = camera


def skin(position, joints, weights, palette):
    real = np.zeros((len(position), 4), dtype=np.float32)
    dual = real.copy()
    for i in range(8):
        transform = palette[joints[:, i]]
        weight = np.where(np.sum(real * transform[:, :4], axis=1) < 0, -weights[:, i], weights[:, i])
        real += transform[:, :4] * weight[:, None]
        dual += transform[:, 4:] * weight[:, None]
    norm = np.linalg.norm(real, axis=1)[:, None]
    real /= np.maximum(norm, 1e-8)
    dual /= np.maximum(norm, 1e-8)
    r, d = real[:, :3], dual[:, :3]
    return position + 2 * (np.cross(r, np.cross(r, position) + real[:, 3:] * position)
                           + real[:, 3:] * d - dual[:, 3:] * r + np.cross(r, d))


def native_atlas(sample):
    setup_camera((3.9, -6, 2.8), (0, -.10, .87), 2.65)
    data = Path(sample).read_bytes()
    vertices, bones, chair_scale = struct.unpack_from("<IIf", data)
    mesh = np.frombuffer(data, dtype=VERTEX, offset=12, count=vertices)
    poses = np.frombuffer(data, dtype="<f4", offset=12 + vertices * VERTEX.itemsize).reshape(7, 12, bones * 8 + 3)
    pigment = np.zeros((vertices, 3), dtype=np.float32)
    for material in np.unique(mesh["material"]):
        path = ROOT / f"SimpleGame/Assets/Models/Monkey_v1/color-{material}.png"
        image = bpy.data.images.load(str(path))
        width, height = image.size
        pixels = np.empty(width * height * 4, dtype=np.float32)
        image.pixels.foreach_get(pixels)
        uv = mesh["uv"][mesh["material"] == material]
        x = np.clip((uv[:, 0] * width).astype(int), 0, width - 1)
        y = np.clip((uv[:, 1] * height).astype(int), 0, height - 1)
        pigment[mesh["material"] == material] = pixels.reshape(height, width, 4)[y, x, :3]
        bpy.data.images.remove(image)
    monkey = make_mesh("Runtime monkey", to_blender(mesh["position"]), pigment, "color_srgb")
    banana = solid_model("honey-skewer")
    cup = solid_model("night-flower-tea")
    chair = solid_model("decor-wooden-chair")
    chair.location.y = .12
    chair.scale = (chair_scale,) * 3
    resident = solid_model("resident-rabbit")
    resident.location = (-.62, -.69, 0)
    resident.rotation_euler.z = 2.1
    resident.scale = (.70,) * 3
    props = (banana, cup, chair, resident)
    frames = []
    for clip, sequence in enumerate(poses):
        for tick, sample_pose in enumerate(sequence):
            palette = sample_pose[:-3].reshape(bones, 8)
            points = skin(mesh["position"], mesh["joints"], mesh["weights"], palette)
            monkey.data.vertices.foreach_set("co", to_blender(points).ravel())
            monkey.data.update()
            for prop in props:
                prop.hide_render = True
            progress = tick / 11
            hand = Vector(to_blender(sample_pose[-3:]))
            if clip in (1, 2) and progress < .56:
                prop = banana if clip == 1 else cup
                prop.hide_render = False
                prop.scale = (.39,) * 3
                prop.location = hand
            if clip in (3, 4):
                chair.hide_render = False
            if clip in (5, 6):
                resident.hide_render = False
                banana.hide_render = progress >= .85
                banana.scale = (.34,) * 3
                target = Vector((-.48, -.55, .53))
                transfer = min(1, max(0, (progress - .39) / .20))
                banana.location = hand.lerp(target, transfer if clip == 5 else 1 - transfer)
            frames.append(frame())
    save_atlas("motion-interactions", frames)


def smoothstep(low, high, value):
    t = np.clip((value - low) / (high - low), 0, 1)
    return t * t * (3 - 2 * t)


def resident_vertices(rest, phase, reaching):
    # Rabbit hip height and the same vertex deformation as EnvironmentShaders.h.
    hip = .5624
    x, y, z = rest.T
    relative_y = y / hip
    if reaching:
        arms = (smoothstep(.43, .78, np.abs(x) / hip) * smoothstep(.55, .88, relative_y)
                * (1 - smoothstep(1.68, 2.01, relative_y)))
        angle = -.95 * phase * arms
        pivot = hip * 1.67
        lift = 0
    else:
        side = smoothstep(-.1, .1, x / hip) * 2 - 1
        hand = smoothstep(.44, .76, np.abs(x) / hip) * smoothstep(.40, .78, relative_y)
        leg = (1 - hand) * (1 - smoothstep(.35, .85, -z / hip))
        swing = np.sin(phase) * side
        angle = (.32 * leg * (1 - smoothstep(.76, 1.15, relative_y))
                 - .32 * hand * (1 - smoothstep(1.15, 1.85, relative_y))) * swing
        pivot = hip * (1 + .78 * hand)
        lift = .12 * hip * np.maximum(0, -side * np.cos(phase)) * leg * (1 - smoothstep(.16, .90, relative_y))
    return np.column_stack((x, np.cos(angle) * (y - pivot) - np.sin(angle) * z + pivot + lift,
                            np.sin(angle) * (y - pivot) + np.cos(angle) * z))


def resident_atlas():
    setup_camera((1.85, -4, 2.2), (0, 0, 1.30), 3.25)
    rabbit = solid_model("resident-rabbit")
    smile = solid_model("resident-rabbit-smile")
    cold = solid_model("resident-rabbit-cold")
    vertices = np.empty(len(rabbit.data.vertices) * 3, dtype=np.float32)
    rabbit.data.vertices.foreach_get("co", vertices)
    points = vertices.reshape(-1, 3)
    rest = np.column_stack((points[:, 0], points[:, 2], -points[:, 1]))
    frames = []
    for clip in range(6):
        for tick in range(12):
            t = tick / 11
            envelope = np.sin(t * np.pi)
            pose = cold if clip == 3 else rabbit
            for obj in (rabbit, smile, cold):
                obj.hide_render = obj != pose
            pose.rotation_euler = (0, 0, 0)
            pose.location = (0, 0, 0)
            pose.scale = (1, 1, 1)
            if pose == rabbit:
                if clip in (0, 4):
                    phase = envelope if clip == 4 else t * 2 * np.pi
                    points = to_blender(resident_vertices(rest, phase, clip == 4))
                else:
                    points = to_blender(rest)
                rabbit.data.vertices.foreach_set("co", points.ravel())
                rabbit.data.update()
            if clip == 1:
                pose.rotation_euler.x = envelope * (.075 + .05 * np.sin(t * 2 * np.pi))
                pose.scale.z += .02 * envelope * np.sin(t * 2 * np.pi)
            elif clip == 2:
                pose.rotation_euler.x = -.12 * envelope
                pose.rotation_euler.z = .22 * envelope * np.sin(t * 4 * np.pi)
            elif clip == 3:
                phase = t * 8 * np.pi
                pose.rotation_euler.z = .023 * np.sin(phase)
                pose.rotation_euler.x = .10 + .025 * np.sin(phase * 1.15)
                pose.scale.z = .965 + .012 * np.cos(phase)
            else:
                pose.rotation_euler.x = .09 * envelope if clip == 4 else .025 * np.sin(t * 2 * np.pi)
                pose.location.z = .035 * abs(np.sin(t * 2 * np.pi)) if clip == 0 else 0
            if clip == 1 and envelope > .2:
                smile.hide_render = False
                smile.location = pose.location
                smile.rotation_euler = pose.rotation_euler
                smile.scale = pose.scale
            if clip == 5:
                pose.scale.z += .014 * np.sin(t * 2 * np.pi)
            frames.append(frame())
    save_atlas("motion-resident-reactions", frames)


try:
    sample = sys.argv[sys.argv.index("--") + 1]
    if sample != "resident-only":
        native_atlas(sample)
    resident_atlas()
finally:
    TEMP.unlink(missing_ok=True)
