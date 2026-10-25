"""Leaf-built canopy and sculpted moss-rock revision; preserves all v01 files.

Run using Blender's bundled Python. All geometry and texture synthesis is original.
This is an art-source revision, not an engine import or performance claim.
"""

import argparse
import json
import math
from pathlib import Path
import random
import sys

import bpy
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_style_pilot as base


ROOT = Path(__file__).resolve().parents[2]
OUTPUT = ROOT / "Art" / "Blender" / "StylePilot_v02"
RNG = random.Random(102602)
SIZE = 1024
base.OUTPUT = OUTPUT
base.SIZE = SIZE


def textures(kind):
    y, x = np.mgrid[0:SIZE, 0:SIZE] / (SIZE - 1)
    grain = np.random.default_rng(102602).normal(0, .003, (SIZE, SIZE))
    broad = .55 * np.sin(x * math.tau * 3 + np.sin(y * math.tau))
    broad += .45 * np.cos(y * math.tau * 4 - np.sin(x * math.tau * 2))
    if kind == "Bark":
        flow = x * 11 + .14 * np.sin(y * math.tau) + .06 * np.sin(y * math.tau * 3)
        grooves = np.maximum(0, np.cos(flow * math.tau)) ** 9
        # A large elliptical knot interrupts the longitudinal fibers.
        knot_r = np.sqrt(((x - .53) * 2.4) ** 2 + ((y - .56) * 1.65) ** 2)
        rings = np.exp(-((knot_r - .19) / .018) ** 2)
        height = .55 - grooves * .17 - rings * .11 + broad * .025
        rgb = np.stack((.92 + broad * .045 - grooves * .13 - rings * .14,
                        .84 + broad * .05 - grooves * .18 - rings * .18,
                        .73 + broad * .04 - grooves * .16 - rings * .18), axis=2)
        roughness = .84 + grooves * .05
    elif kind == "Leaf":
        ridge = np.exp(-((x - .5) / .012) ** 2)
        branch = np.zeros_like(x)
        for i in range(1, 6):
            line = i * .135 + .05 + np.abs(x - .5) * .80
            branch += np.exp(-((y - line) / .010) ** 2) * (1 - np.abs(x - .5))
        height = .47 + ridge * .09 + branch * .025 + broad * .004
        light = .90 + .10 * y + .055 * np.sin(x * math.pi) + .025 * broad
        rgb = np.stack((light + ridge * .06, light + ridge * .045, light * .87), axis=2)
        roughness = .76 + (1 - y) * .08
    elif kind == "Stone":
        bands = np.sin((y * 4.5 + .11 * np.sin(x * math.tau * 2)) * math.tau)
        fissures = np.exp(-(np.sin((x * 2.2 + y * .9) * math.tau) / .055) ** 2)
        height = .50 + broad * .045 + bands * .009 - fissures * .025
        rgb = np.stack((.94 + broad * .045 + bands * .018 - fissures * .045,
                        .92 + broad * .045 + bands * .015 - fissures * .047,
                        .86 + broad * .04 + bands * .012 - fissures * .045), axis=2)
        roughness = .87 + broad * .025
    else:
        fibers = np.sin(x * math.tau * 41) * np.cos(y * math.tau * 33)
        height = .50 + broad * .05 + fibers * .018
        rgb = np.stack((.92 + broad * .08, .96 + broad * .065,
                        .76 + broad * .06), axis=2)
        roughness = .95 + broad * .015
    rgb += grain[:, :, None]
    color = base.image_file(kind + "_BaseColor", rgb)
    height_image = base.image_file(kind + "_Height", np.repeat(height[:, :, None], 3, axis=2), True)
    roughness_image = base.image_file(kind + "_Roughness", np.repeat(roughness[:, :, None], 3, axis=2), True)
    # Derivatives in UV units, not pixel units; resolution changes do not flatten normals.
    dx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * SIZE * .016
    dy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * SIZE * .016
    normal = np.stack((-dx, -dy, np.ones_like(dx)), axis=2)
    normal /= np.linalg.norm(normal, axis=2, keepdims=True)
    normal_image = base.image_file(kind + "_NormalGL", normal * .5 + .5, True)
    return color, height_image, roughness_image, normal_image


def material(name, rgb, maps):
    mat = base.material(name, rgb, maps)
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    attribute = nodes.new("ShaderNodeVertexColor")
    attribute.layer_name = "Color"
    attribute.location = (-650, 450)
    tint = next(node for node in nodes if node.type == "MIX_RGB")
    links.new(attribute.outputs["Color"], tint.inputs[2])
    bsdf = nodes.get("Principled BSDF")
    bsdf.inputs["Specular IOR Level"].default_value = .16
    return mat


def mesh_object(name, vertices, faces, uv, mat, collection, colors=None, sway=0):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(vertices, [], faces)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    collection.objects.link(obj)
    base.finish_mesh(obj, mat, collection, sway)
    layer = mesh.uv_layers.new(name="UVMap")
    for face in mesh.polygons:
        face.use_smooth = True
        for loop in face.loop_indices:
            index = mesh.loops[loop].vertex_index
            layer.data[loop].uv = uv[index]
            if colors:
                mesh.color_attributes["Color"].data[loop].color = (*base.linear_color(colors[index]), 1)
    return obj


def curved_limb(name, points, radii, mat, collection, sides=18):
    points = [Vector(p) for p in points]
    vertices, faces, uv, colors = [], [], [], []
    length = 0
    for j, (point, radius) in enumerate(zip(points, radii)):
        if j:
            length += (point - points[j - 1]).length
        tangent = (points[min(len(points) - 1, j + 1)] - points[max(0, j - 1)]).normalized()
        axis = tangent.cross(Vector((0, 1, 0))).normalized()
        other = tangent.cross(axis).normalized()
        for i in range(sides + 1):
            angle = math.tau * i / sides
            radial = radius * (1 + .065 * math.sin(angle * 5 + j * .3))
            vertices.append(point + radial * (axis * math.cos(angle) + other * math.sin(angle)))
            uv.append((i / sides, length / 1.9))
            shade = .95 + .07 * math.cos(angle - .5) + .02 * math.sin(j * 1.7)
            colors.append(tuple(c * shade for c in (.46, .315, .19)))
    for j in range(len(points) - 1):
        for i in range(sides):
            a = j * (sides + 1) + i
            faces.append((a, a + 1, a + sides + 2, a + sides + 1))
    faces.append(tuple(reversed(range(sides))))
    faces.append(tuple((len(points) - 1) * (sides + 1) + i for i in range(sides)))
    return mesh_object(name, vertices, faces, uv, mat, collection, colors)


class LeafBatch:
    def __init__(self):
        self.vertices, self.faces, self.uv, self.colors = [], [], [], []

    def add(self, start, end, width, color, curl=.05):
        start, end = Vector(start), Vector(end)
        along = end - start
        across = Vector((-along.y, along.x, .04)).normalized()
        offset = len(self.vertices)
        segments = 6
        for row in range(segments + 1):
            t = row / segments
            half_width = width * max(.012, math.sin(math.pi * t) ** .82)
            for col in range(3):
                s = col - 1
                p = start + along * t + across * half_width * s
                p.z += curl * math.sin(t * math.pi) - .045 * abs(s) * math.sin(t * math.pi)
                self.vertices.append(p)
                self.uv.append((col / 2, t))
                shade = .83 + .19 * t + .07 * (1 - abs(s))
                self.colors.append(tuple(min(.98, c * shade) for c in color))
        for row in range(segments):
            for col in range(2):
                a = offset + row * 3 + col
                self.faces.append((a, a + 3, a + 4, a + 1))

    def create(self, name, mat, collection, sway=1):
        return mesh_object(name, self.vertices, self.faces, self.uv, mat, collection,
                           self.colors, sway)


def build_tree(collection, mats):
    trunk = [(.00, 0, .015), (-.035, 0, .17), (-.055, .008, .40),
             (-.028, .01, .70), (.035, .015, 1.03), (.12, .02, 1.36),
             (.12, .04, 1.69), (.06, .04, 1.99), (.02, .06, 2.23)]
    curved_limb("Trunk_Sculpted", trunk, [.245, .205, .167, .146, .132, .115, .085, .05, .018],
                mats["bark"], collection, 24)
    for i in range(7):
        angle = i * math.tau / 7 + RNG.uniform(-.12, .12)
        x, y = math.cos(angle), math.sin(angle)
        curved_limb("Root_Flow_%02d" % i,
                    [(x * .48, y * .43, .025), (x * .32, y * .29, .075),
                     (x * .15, y * .14, .21), (-.025, .01, .46)],
                    [.018, .060, .095, .12], mats["bark"], collection, 12)
    centers = [(-.72, -.13, 2.00), (.65, -.13, 2.10), (-.18, .53, 2.24),
               (.38, .43, 2.41), (-.38, -.45, 2.42), (.28, -.41, 2.56),
               (-.16, .03, 2.78), (-.65, .28, 2.40), (.75, .17, 2.46)]
    for i, center in enumerate(centers):
        tip = Vector(center)
        curved_limb("Branch_Fork_%02d" % i,
                    [(.07, .02, 1.1 + i * .08), (tip.x * .40, tip.y * .40, tip.z - .45),
                     (tip.x * .8, tip.y * .8, tip.z - .13), tip],
                    [.075 - i * .003, .052, .027, .007], mats["bark"], collection, 12)
        batch = LeafBatch()
        for shoot in range(13):
            a = shoot * 2.39996 + i * .39
            r = math.sqrt((shoot + .5) / 13)
            p = tip + Vector((math.cos(a) * .50 * r, math.sin(a) * .46 * r,
                              .22 * (1 - r) + RNG.uniform(-.08, .09)))
            yaw = a + RNG.uniform(-.4, .4)
            direction = Vector((math.cos(yaw), math.sin(yaw), RNG.uniform(-.35, .25)))
            # Alternating leaf sprays produce a lobed canopy with real gaps.
            for k in range(5):
                leaf_angle = yaw + (-1 if k % 2 else 1) * (.65 + .12 * (k % 3))
                start = p + direction * (k * .035)
                reach = RNG.uniform(.24, .36)
                end = start + Vector((math.cos(leaf_angle) * reach, math.sin(leaf_angle) * reach,
                                      RNG.uniform(-.14, .07)))
                palette = [(.40, .49, .22), (.48, .55, .27), (.56, .61, .31), (.62, .65, .36)]
                color = palette[min(3, max(0, int((tip.z - 1.9) * 2.3) + RNG.randrange(2)))]
                batch.add(start, end, RNG.uniform(.075, .115), color, RNG.uniform(.025, .065))
        batch.create("LeafSpray_%02d" % i, mats["leaf"], collection)
    # Low-contrast sculpted knot in front, not a stamped repeating bark texture.
    for ring, radius in enumerate((.070, .050)):
        points = []
        for step in range(25):
            t = step / 24 * math.tau
            points.append((.025 + radius * math.cos(t), -.129 - .012 * math.sin(t),
                           .88 + radius * 1.65 * math.sin(t)))
        curved_limb("Bark_Knot_%d" % ring, points, [.006] * len(points), mats["bark"], collection, 6)
    # Curved cross sections can dip below the root plane. Flatten only the
    # contact strip so the authored asset remains ground-centered for export.
    for obj in collection.objects:
        if obj.type == "MESH":
            for vertex in obj.data.vertices:
                vertex.co.z = max(.008, vertex.co.z)
            obj.data.update()
    return centers


def make_rig(collection, centers):
    data = bpy.data.armatures.new("Broadleaf_v02_Skeleton")
    rig = bpy.data.objects.new("Broadleaf_v02_Wind_Rig", data)
    collection.objects.link(rig)
    bpy.ops.object.select_all(action="DESELECT")
    rig.select_set(True)
    bpy.context.view_layer.objects.active = rig
    bpy.ops.object.mode_set(mode="EDIT")
    root = data.edit_bones.new("root")
    root.head, root.tail = (0, 0, 0), (0, 0, .95)
    crown = data.edit_bones.new("crown")
    crown.head, crown.tail = (0, 0, .95), (.08, .03, 2.1)
    crown.parent = root
    for i, center in enumerate(centers):
        bone = data.edit_bones.new("spray_%02d" % i)
        bone.head, bone.tail = (.08, .03, 1.7), center
        bone.parent = crown
    bpy.ops.object.mode_set(mode="OBJECT")
    for obj in collection.objects:
        if obj.type != "MESH":
            continue
        root_group = obj.vertex_groups.new(name="root")
        crown_group = obj.vertex_groups.new(name="crown")
        spray_group = None
        if obj.name.startswith("LeafSpray_"):
            spray_group = obj.vertex_groups.new(name="spray_" + obj.name[-2:])
        for v in obj.data.vertices:
            height = (obj.matrix_world @ v.co).z
            weight = max(0, min(1, (height - .85) / 1.20))
            if spray_group:
                spray_group.add([v.index], 1, "REPLACE")
            else:
                root_group.add([v.index], 1 - weight, "REPLACE")
                crown_group.add([v.index], weight, "REPLACE")
            obj.data.attributes["sway_weight"].data[v.index].value = weight
        modifier = obj.modifiers.new("Wind skin", "ARMATURE")
        modifier.object = rig
    for index, bone in enumerate(rig.pose.bones):
        if bone.name == "root":
            continue
        bone.rotation_mode = "XYZ"
        phase = index * .53
        amplitude = .016 if bone.name == "crown" else .026
        for frame in range(1, 122, 15):
            t = (frame - 1) / 120 * math.tau
            bone.rotation_euler = (amplitude * .55 * (math.sin(t + phase) - math.sin(phase)),
                                   amplitude * (math.sin(t) + .15 * math.sin(2 * t)), 0)
            bone.keyframe_insert("rotation_euler", frame=frame, group=bone.name)
    rig.animation_data.action.name = "Broadleaf_v02_Layered_Wind_4s"
    rig.show_in_front = True
    bpy.ops.object.select_all(action="DESELECT")


def moss_field(x, y, radius):
    angle = math.atan2(y, x)
    edge = radius * (1 + .11 * math.sin(angle * 5 + .8) + .055 * math.cos(angle * 9))
    return edge - math.sqrt(x * x + (y * 1.10) ** 2)


def moss_patch(rock, radius, mat, collection, name):
    mesh = rock.data
    bvh = BVHTree.FromPolygons([v.co for v in mesh.vertices], [list(p.vertices) for p in mesh.polygons])
    vertices, faces, uv, colors = [], [], [], []
    vertex_lookup = {}

    def surface(p):
        hit, normal, _, _ = bvh.ray_cast(Vector((p.x, p.y, 2)), Vector((0, 0, -1)), 4)
        if hit is None:
            raise RuntimeError("Moss patch outside its host rock")
        return hit + Vector((0, 0, .005))

    def append_polygon(points):
        ids = []
        for p in points:
            key = tuple(round(c, 5) for c in p)
            if key in vertex_lookup:
                ids.append(vertex_lookup[key])
                continue
            ids.append(len(vertices))
            vertex_lookup[key] = len(vertices)
            # Tessellate on the host's actual triangle planes. A projected XY
            # grid can cut back through a ridge between its sampled vertices.
            vertices.append(p + Vector((0, 0, .004)))
            uv.append((p.x * 2, p.y * 2))
            t = min(1, max(0, moss_field(p.x, p.y, radius) / .16))
            c = (.53 - .11 * t, .55 - .07 * t, .29 - .07 * t)
            colors.append(c)
        if len(ids) >= 3:
            faces.append(ids)

    def clip(points):
        result = []
        for a, b in zip(points, points[1:] + points[:1]):
            fa, fb = moss_field(a.x, a.y, radius), moss_field(b.x, b.y, radius)
            if fa >= 0:
                result.append(a)
            if (fa >= 0) != (fb >= 0):
                result.append(a.lerp(b, fa / (fa - fb)))
        return result

    mesh.calc_loop_triangles()
    divisions = 3
    for triangle in mesh.loop_triangles:
        if triangle.normal.z <= .05:
            continue
        p0, p1, p2 = (mesh.vertices[index].co for index in triangle.vertices)
        du, dv = (p1 - p0) / divisions, (p2 - p0) / divisions
        for i in range(divisions):
            for j in range(divisions - i):
                a = p0 + du * i + dv * j
                candidates = [[a, a + du, a + dv]]
                if i + j < divisions - 1:
                    candidates.append([a + du, a + du + dv, a + dv])
                for tri in candidates:
                    points = clip(tri)
                    if len(points) >= 3:
                        append_polygon(points)
    patch = mesh_object(name, vertices, faces, uv, mat, collection, colors)
    patch.location = rock.location
    # Sparse short curled blades soften the edge without a floating blanket.
    blades = LeafBatch()
    for i in range(64):
        a = i * 2.39996
        r = radius * math.sqrt((i + .2) / 65) * RNG.uniform(.78, .95)
        p = surface(Vector((math.cos(a) * r, math.sin(a) * r * .85, 0)))
        q = p + Vector((math.cos(a) * .022, math.sin(a) * .022, .005 + RNG.random() * .009))
        blades.add(p, q, .007, (.49, .55, .26), .004)
    tips = blades.create(name + "_Tips", mat, collection, 0)
    tips.location = rock.location


def build_rocks(collection, mats):
    shapes = [((0, .03, .46), (.73, .60, .67), .46),
              ((.59, -.18, .25), (.43, .39, .37), .25),
              ((-.47, -.26, .17), (.30, .28, .25), .17)]
    for i, (center, scale, radius) in enumerate(shapes):
        rock = base.blob("Sculpted_Boulder_%02d" % i, center, scale, mats["stone"], collection,
                         subdivision=3, irregular=.085)
        for v in rock.data.vertices:
            p = v.co
            for normal, distance in [(Vector((.5, -.2, 1)).normalized(), scale[2] * .73),
                                      (Vector((.9, -.6, .2)).normalized(), scale[0] * .76),
                                      (Vector((-.6, -.8, .1)).normalized(), scale[0] * .78)]:
                excess = p.dot(normal) - distance
                if excess > 0:
                    p -= normal * excess * .94
            p.z = max(p.z, -center[2] + .018)
        rock.data.update()
        attr = rock.data.color_attributes["Color"]
        for loop in rock.data.loops:
            p = rock.data.vertices[loop.vertex_index].co
            value = .91 + .12 * (p.z / scale[2] + .5) + .025 * math.sin(p.x * 13 + p.z * 8)
            attr.data[loop.index].color = (*base.linear_color(tuple(c * value for c in (.59, .58, .53))), 1)
        moss_patch(rock, radius, mats["moss"], collection, "Soft_Moss_%02d" % i)
    # Three chips establish scale and fractured stone without scattered clutter.
    for i, (p, s) in enumerate([((.22, -.61, .045), (.095, .075, .06)),
                                ((-.58, -.49, .035), (.075, .060, .045)),
                                ((.80, .20, .035), (.080, .065, .045))]):
        chip = base.blob("Stone_Chip_%02d" % i, p, s, mats["stone"], collection, irregular=.14)
        for v in chip.data.vertices:
            v.co.z = max(v.co.z, -p[2] + .012)


def asset_report(collection):
    result = {"mesh_objects": 0, "source_triangles": 0, "vertices": 0}
    for obj in collection.objects:
        if obj.type == "MESH":
            obj.data.calc_loop_triangles()
            result["mesh_objects"] += 1
            result["source_triangles"] += len(obj.data.loop_triangles)
            result["vertices"] += len(obj.data.vertices)
    return result


def build(render=True):
    for path in (OUTPUT, OUTPUT / "Textures", OUTPUT / "Renders"):
        path.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.context.preferences.filepaths.save_version = 0
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 64
    scene.cycles.use_denoising = True
    scene.render.resolution_x, scene.render.resolution_y = 1400, 1000
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.fps = 30
    scene.frame_start, scene.frame_end = 1, 120
    scene.view_settings.view_transform = "Standard"
    scene.world = bpy.data.worlds.new("Warm neutral studio")
    scene.world.use_nodes = True
    scene.world.node_tree.nodes["Background"].inputs[0].default_value = (.50, .54, .57, 1)
    scene.world.node_tree.nodes["Background"].inputs[1].default_value = .45
    maps = {kind: textures(kind) for kind in ("Bark", "Leaf", "Stone", "Moss")}
    mats = {"bark": material("Warm carved bark", (.46, .315, .19), maps["Bark"]),
            "leaf": material("Painted olive leaves", (.53, .59, .28), maps["Leaf"]),
            "stone": material("Warm layered stone", (.59, .58, .53), maps["Stone"]),
            "moss": material("Soft feathered moss", (.45, .51, .24), maps["Moss"])}
    tree = bpy.data.collections.new("Pilot_v02_Broadleaf")
    rock = bpy.data.collections.new("Pilot_v02_MossRock")
    stage = bpy.data.collections.new("Preview_Stage_NOT_EXPORT")
    for collection in (tree, rock, stage):
        scene.collection.children.link(collection)
    centers = build_tree(tree, mats)
    make_rig(tree, centers)
    build_rocks(rock, mats)
    for name, collection, p in [("Tree_display", tree, (-1.15, 0, 0)),
                                 ("Rock_display", rock, (1.55, -.35, 0))]:
        obj = bpy.data.objects.new(name, None)
        obj.instance_type, obj.instance_collection = "COLLECTION", collection
        stage.objects.link(obj)
        obj.location = p
        bpy.context.view_layer.layer_collection.children[collection.name].exclude = True
    bpy.ops.mesh.primitive_cylinder_add(vertices=96, radius=1, depth=.12, location=(.1, 0, -.07))
    ground = bpy.context.object
    ground.name = "Preview terrain plinth"
    ground.scale = (3.6, 2.1, 1)
    base.move_collection(ground, stage)
    ground.data.materials.append(base.material("Quiet earth sage", (.56, .59, .40)))
    bevel = ground.modifiers.new("Soft earth edge", "BEVEL")
    bevel.width, bevel.segments = .07, 3
    bpy.ops.mesh.primitive_plane_add(size=200, location=(0, 0, -.16))
    floor = bpy.context.object
    floor.name = "Studio backdrop"
    base.move_collection(floor, stage)
    floor.data.materials.append(base.material("Parchment background", (.82, .79, .68)))
    # Same lighting, camera angle, exposure and composition as v01 for comparison.
    base.area_light("Soft afternoon key", (-3, -4, 7), 650, (1, .88, .72), 5)
    base.area_light("Cool sky fill", (5, 1, 6), 350, (.78, .86, 1), 5)
    data = bpy.data.cameras.new("Game matched quarter view")
    camera = bpy.data.objects.new(data.name, data)
    scene.collection.objects.link(camera)
    target = Vector((0, 0, 1.15))
    camera.location = target + Vector((8, -8, 8))
    camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
    data.type, data.ortho_scale = "ORTHO", 7.4
    scene.camera = camera
    scene.frame_set(1)
    scene["pipeline_stage"] = "01 quality revision v02; not engine runtime validation"
    scene["wind_note"] = "11 bones, separate canopy spray motion, 4 second closed loop"
    scene["textures_note"] = "1024px authored procedural maps; not high-poly sculpt bakes"
    source = OUTPUT / "Forest_Tone_Pilots_v02.blend"
    bpy.ops.wm.save_as_mainfile(filepath=str(source))
    if render:
        scene.render.filepath = str(OUTPUT / "Renders" / "01_day_quarterview.png")
        bpy.ops.render.render(write_still=True)
        # All material color is sourced from the same Color attribute, making
        # this an explicit texture-free comparison rather than material tint fallback.
        links_to_restore = []
        for mat in mats.values():
            bsdf = mat.node_tree.nodes.get("Principled BSDF")
            for socket in (bsdf.inputs["Base Color"], bsdf.inputs["Normal"]):
                for link in list(socket.links):
                    links_to_restore.append((mat, link.from_socket, link.to_socket))
                    mat.node_tree.links.remove(link)
            attribute = next(n for n in mat.node_tree.nodes if n.type == "VERTEX_COLOR")
            mat.node_tree.links.new(attribute.outputs["Color"], bsdf.inputs["Base Color"])
        scene.render.filepath = str(OUTPUT / "Renders" / "02_vertex_color_approximation.png")
        bpy.ops.render.render(write_still=True)
        for mat in mats.values():
            bsdf = mat.node_tree.nodes.get("Principled BSDF")
            for link in list(bsdf.inputs["Base Color"].links):
                mat.node_tree.links.remove(link)
        for mat, start, end in links_to_restore:
            mat.node_tree.links.new(start, end)
        # A second angle reveals actual rock/moss geometry; not image post-editing.
        target = Vector((1.55, -.35, .36))
        camera.location = target + Vector((6, -8, 5))
        camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
        data.ortho_scale = 2.45
        scene.render.filepath = str(OUTPUT / "Renders" / "03_rock_detail.png")
        bpy.ops.render.render(write_still=True)
    report = {"stage": "01_quality_revision_v02", "source": source.name,
              "blender": bpy.app.version_string, "seed": 102602,
              "assets": {c.name: asset_report(c) for c in (tree, rock)},
              "leaf_count": 9 * 13 * 5, "rig_bones": 11, "texture_resolution": SIZE,
              "texture_sets": list(maps), "v01_preserved": True,
              "runtime": "not imported; LOD and engine cost still require measurement"}
    (OUTPUT / "manifest.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print("STYLE_PILOT_V02_COMPLETE", json.dumps(report))


if __name__ == "__main__":
    parser = argparse.ArgumentParser()
    parser.add_argument("--no-render", action="store_true")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
    build(not args.no_render)
