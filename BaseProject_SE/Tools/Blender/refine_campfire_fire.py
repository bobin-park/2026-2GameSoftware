"""Refine only campfire FX in a new editable v02; preserve v01 and static geometry.

Procedural emissive volumes, temperature gradients, turbulent wisps and sparse sparks.
Art-approval rendering only, not an engine volumetric implementation or FPS claim.
"""
import hashlib
import json
import math
from pathlib import Path
import random
import struct
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_campfire_preview as original

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "Art/Blender/Campfire_v01/Woodland_Campfire_v01.blend"
OUTPUT = ROOT / "Art/Blender/Campfire_v02"
RNG = random.Random(102611)


def static_hash():
    digest = hashlib.sha256()
    for obj in sorted(bpy.data.collections["Campfire_Static_Stones_Logs"].objects, key=lambda o: o.name):
        if obj.type != "MESH":
            continue
        digest.update(obj.name.encode())
        for row in obj.matrix_world:
            digest.update(struct.pack("<4f", *row))
        for vertex in obj.data.vertices:
            digest.update(struct.pack("<3f", *vertex.co))
        for polygon in obj.data.polygons:
            digest.update(struct.pack("<I", len(polygon.vertices)))
            digest.update(struct.pack("<" + "I" * len(polygon.vertices), *polygon.vertices))
        for entry in obj.data.color_attributes["Color"].data:
            digest.update(struct.pack("<4f", *entry.color))
    return digest.hexdigest()


def volume_material(name, hot=False, smoke=False):
    mat = bpy.data.materials.new(name)
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    nodes.clear()
    output = nodes.new("ShaderNodeOutputMaterial")
    volume = nodes.new("ShaderNodeVolumePrincipled")
    links.new(volume.outputs["Volume"], output.inputs["Volume"])
    coordinates = nodes.new("ShaderNodeTexCoord")
    noise = nodes.new("ShaderNodeTexNoise")
    noise.noise_dimensions = "4D"
    noise.inputs["Scale"].default_value = 5.5 if smoke else 4.2
    noise.inputs["Detail"].default_value = 3.5
    noise.inputs["Roughness"].default_value = .68
    noise.inputs["Distortion"].default_value = 1.6
    links.new(coordinates.outputs["Generated"], noise.inputs["Vector"])
    # A closed phase curve makes an editable preview flicker without running a fluid simulation.
    for frame in range(1, 122, 15):
        noise.inputs["W"].default_value = .65 * math.sin((frame - 1) / 120 * math.tau)
        noise.inputs["W"].keyframe_insert("default_value", frame=frame)
    split = nodes.new("ShaderNodeSeparateXYZ")
    links.new(coordinates.outputs["Generated"], split.inputs[0])
    def math_node(operation, a=None, b=None):
        node = nodes.new("ShaderNodeMath")
        node.operation = operation
        for i, value in enumerate((a, b)):
            if value is None:
                continue
            if isinstance(value, (int, float)):
                node.inputs[i].default_value = value
            else:
                links.new(value, node.inputs[i])
        return node.outputs[0]
    # Fade towards the top; break up the volume into rolling, semi-transparent wisps.
    breakup = nodes.new("ShaderNodeValToRGB")
    breakup.color_ramp.elements[0].position = .20
    breakup.color_ramp.elements[0].color = (0, 0, 0, 1)
    breakup.color_ramp.elements[1].position = .80
    breakup.color_ramp.elements[1].color = (1, 1, 1, 1)
    links.new(noise.outputs["Fac"], breakup.inputs[0])
    top = math_node("SUBTRACT", .95, math_node("MULTIPLY", split.outputs["Z"], .30))
    weight = math_node("MULTIPLY", breakup.outputs["Color"], top)
    # Radial fade makes the silhouette luminous and soft, not an opaque polygon shell.
    x = math_node("SUBTRACT", split.outputs["X"], .5)
    y = math_node("SUBTRACT", split.outputs["Y"], .5)
    radius = math_node("ADD", math_node("MULTIPLY", x, x), math_node("MULTIPLY", y, y))
    edge = math_node("MAXIMUM", math_node("SUBTRACT", 1., math_node("MULTIPLY", radius, 4.)), 0.)
    weight = math_node("MULTIPLY", weight, edge)
    volume.inputs["Anisotropy"].default_value = .1
    volume.inputs["Blackbody Intensity"].default_value = 0
    if smoke:
        volume.inputs["Color"].default_value = (.20, .18, .16, 1)
        links.new(math_node("MULTIPLY", weight, .10), volume.inputs["Density"])
    else:
        volume.inputs["Density"].default_value = .015
        volume.inputs["Color"].default_value = (.8, .24, .035, 1)
        color = nodes.new("ShaderNodeValToRGB")
        ramp = color.color_ramp
        ramp.elements.remove(ramp.elements[1])
        stops = ((0., (1., .50, .065, 1)), (.30, (1., .25, .012, 1)),
                 (.72, (1., .11, .003, 1)), (1., (.8, .055, .002, 1)))
        if hot:
            stops = ((0., (1., .92, .56, 1)), (.38, (1., .66, .15, 1)),
                     (.75, (1., .24, .012, 1)), (1., (.6, .045, .002, 1)))
        for i, (position, rgba) in enumerate(stops):
            entry = ramp.elements[0] if i == 0 else ramp.elements.new(position)
            entry.position, entry.color = position, rgba
        links.new(split.outputs["Z"], color.inputs[0])
        links.new(color.outputs["Color"], volume.inputs["Emission Color"])
        links.new(math_node("MULTIPLY", weight, 24. if hot else 28.), volume.inputs["Emission Strength"])
    return mat


def tongue(name, p, height, width, phase, mat, target):
    vertices, uv, faces = [], [], []
    segments, sides = 24, 24
    for j in range(segments + 1):
        t = j / segments
        # A rounded base and asymmetrically curling top, with multiple small secondary lobes.
        radius = width * max(.006, math.sin(math.pi * (.10 + .90 * t)) ** .80)
        radius *= 1 + .10 * math.sin(t * 15 + phase)
        center = Vector(p) + Vector((width * .65 * math.sin(t * 5.7 + phase) * t,
                                      width * .42 * math.cos(t * 6.5 + phase) * t, height * t))
        for i in range(sides):
            angle = math.tau * i / sides
            variation = 1 + .07 * math.sin(angle * 3 + t * 12 + phase)
            vertices.append(center + Vector((math.cos(angle) * radius * variation,
                                               math.sin(angle) * radius * .72 * variation, 0)))
            uv.append((i / sides, t))
    for j in range(segments):
        for i in range(sides):
            a, b = j * sides + i, j * sides + (i + 1) % sides
            faces.append((a, b, b + sides, a + sides))
    faces.extend((tuple(reversed(range(sides))), tuple(segments * sides + i for i in range(sides))))
    return original.art.mesh_object(name, vertices, faces, uv, mat, target)


def main():
    (OUTPUT / "Renders").mkdir(parents=True, exist_ok=True)
    source_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    scene = bpy.context.scene
    fx = bpy.data.collections["Campfire_FX_Separate_PREVIEW"]
    scene.view_layers[0].layer_collection.children[fx.name].exclude = False
    before = static_hash()
    # Modify only FX in memory; save to v02, never to the original source.
    for obj in list(fx.objects):
        if obj.name.startswith("Ember_"):
            continue
        bpy.data.objects.remove(obj, do_unlink=True)
    amber = volume_material("Fire_v02_Amber_Turbulent_Volume")
    hot = volume_material("Fire_v02_Hot_Core_Volume", hot=True)
    smoke = volume_material("Fire_v02_Subtle_Smoke", smoke=True)
    flames = []
    specs = (((-.04, .05, .23), .94, .23), ((-.24, -.05, .24), .62, .16),
             ((.24, .04, .24), .73, .16), ((.05, -.20, .23), .58, .17),
             ((-.08, .23, .22), .65, .14))
    for i, (p, height, width) in enumerate(specs):
        flames.append(tongue("Fire_v02_Outer_%02d" % i, p, height, width, i * 1.7, amber, fx))
        core = Vector(p) + Vector((.015, -.025, -.015))
        flames.append(tongue("Fire_v02_Core_%02d" % i, core, height * .70, width * .66, i * 1.7, hot, fx))
    rig = original.rig_flames(fx, flames)
    rig.animation_data.action.name = "Campfire_v02_Fire_4s_PREVIEW"
    # Very faint smoke, kept out of the bright flame silhouette.
    tongue("Fire_v02_Thin_Smoke", (.03, .08, 1.04), .62, .15, .8, smoke, fx)
    spark_mat = original.emission("Fire_v02_Ember_Sparks", (1., .40, .055), 5.)
    for i in range(13):
        a = RNG.random() * math.tau
        radius = RNG.uniform(.05, .36)
        z = RNG.uniform(.45, 1.53)
        p = Vector((math.cos(a) * radius, math.sin(a) * radius, z))
        length = RNG.uniform(.012, .035)
        obj = original.art.curved_limb("Fire_v02_Spark_%02d" % i,
            [p, p + Vector((.004, -.003, length))], [.0033, .0008], spark_mat, fx, sides=4)
        for frame in (1, 31, 61, 91, 121):
            phase = (frame - 1) / 120 * math.tau
            obj.location = (.016 * math.sin(phase + i) - .016 * math.sin(i), 0,
                            .06 * (math.sin(phase + i * .4) - math.sin(i * .4)))
            obj.keyframe_insert("location", frame=frame)
    scene.frame_set(31)
    scene.view_layers[0].layer_collection.children[fx.name].exclude = True
    scene.cycles.samples = 56
    scene.cycles.volume_step_rate = .5
    scene.cycles.volume_max_steps = 256
    scene.render.resolution_x, scene.render.resolution_y = 1920, 1080
    # Restrained compositor glow: maintain orange contours, don't turn the whole flame white.
    scene.use_nodes = True
    tree = bpy.data.node_groups.new("Campfire_v02_Soft_Glow", "CompositorNodeTree")
    scene.compositing_node_group = tree
    tree.interface.new_socket(name="Image", in_out="OUTPUT", socket_type="NodeSocketColor")
    render = tree.nodes.new("CompositorNodeRLayers")
    glare = tree.nodes.new("CompositorNodeGlare")
    glare.inputs["Type"].default_value = "Fog Glow"
    glare.inputs["Quality"].default_value = "High"
    glare.inputs["Threshold"].default_value = 1.5
    glare.inputs["Strength"].default_value = .14
    output = tree.nodes.new("NodeGroupOutput")
    tree.links.new(render.outputs["Image"], glare.inputs["Image"])
    tree.links.new(glare.outputs["Image"], output.inputs[0])
    light = bpy.data.objects["Local fire glow PREVIEW"]
    light.data.energy = 35
    light.data.color = (1., .33, .075)
    bpy.data.curves["모닥불 · 모델 제안"].body = "모닥불 · 불꽃 개선안"
    after = static_hash()
    if before != after:
        raise RuntimeError("Static stone/log geometry or colors changed")
    scene["scope"] = "Fire v02 art approval only; volume material/compositor not yet a runtime implementation"
    bpy.context.preferences.filepaths.save_version = 0
    bpy.context.preferences.filepaths.file_preview_type = "NONE"
    bpy.ops.file.pack_all()
    bpy.ops.wm.save_as_mainfile(filepath=str(OUTPUT / "Woodland_Campfire_Fire_v02.blend"))
    scene.render.filepath = str(OUTPUT / "Renders/01_refined_comparison.png")
    bpy.ops.render.render(write_still=True)
    for obj in scene.objects:
        if obj.type == "FONT":
            obj.hide_render = True
    target = Vector((1.2, 1.2, .45))
    camera = scene.camera
    camera.location = target + Vector((7, -9, 7))
    camera.rotation_euler = (target - camera.location).to_track_quat("-Z", "Y").to_euler()
    camera.data.ortho_scale = 2.95
    scene.render.resolution_x, scene.render.resolution_y = 1400, 1100
    world = scene.world.node_tree.nodes["Background"]
    world.inputs[0].default_value = (.16, .23, .38, 1)
    world.inputs[1].default_value = .11
    bpy.data.objects["Soft afternoon key"].data.energy = 65
    bpy.data.objects["Soft sky fill"].data.energy = 90
    light.data.energy = 48
    scene.render.filepath = str(OUTPUT / "Renders/02_refined_night.png")
    bpy.ops.render.render(write_still=True)
    if hashlib.sha256(SOURCE.read_bytes()).hexdigest() != source_hash:
        raise RuntimeError("v01 source changed")
    report = {"source": SOURCE.relative_to(ROOT).as_posix(), "source_sha256": source_hash,
              "static_geometry_color_hash": before, "static_unchanged": before == after,
              "fx": "procedural turbulent emissive volumes; hot cores; soft edges; sparks; subtle smoke",
              "rig_bones": len(rig.data.bones), "loop_seconds": 4, "game_imported": False,
              "runtime_note": "Bake/translate approved look to existing sprite/quad FX; no game volume pass added",
              "user_approved": False, "performance_verified": False}
    (OUTPUT / "manifest.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print("CAMPFIRE_FIRE_V02_COMPLETE", json.dumps(report))


if __name__ == "__main__":
    main()
