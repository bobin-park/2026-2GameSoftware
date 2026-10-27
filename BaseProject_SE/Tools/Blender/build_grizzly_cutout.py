"""Approved hand-inked grizzly: native Blender 2D skinned cutout, not a new 3D bear.

Twelve editable actions, eight frames each; fixed canvas/foot anchor throughout.
The game reads the baked sheet, never the authoring rig. No external Python packages.
"""
import json
import math
from pathlib import Path

import bpy
import numpy as np
from mathutils import Vector

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "Art/Blender/GrizzlyCutout_v01"
OUT = ROOT / "SimpleGame/Assets/Sprites/Grizzly"
SOURCE = ROOT / "Art/Concept/Grizzly_v02/grizzly-design-v2.png"
CLIPS = ["idle", "walk", "sweep_windup", "sweep_strike", "slam_windup", "slam_strike",
         "leap_windup", "leap_strike", "recovery", "roar", "hit", "death"]
SIZE = 256


def point(u, v):
    return Vector(((u - .5) * 6.8, .20 + v * 5.65, 0))


def pose(clip, t):
    s = math.sin(math.pi * t)
    cycle = math.sin(2 * math.pi * t)
    # dx/dy are camera-plane offsets; angles in degrees; scales are local XY.
    p = {}
    def setp(name, dx=0, dy=0, angle=0, sx=1, sy=1):
        p[name] = (dx, dy, angle, sx, sy)
    setp("chest", dy=.035 * cycle)
    if clip == "idle":
        setp("chest", dy=.04 * cycle, sx=1 + .008 * cycle, sy=1 + .012 * cycle)
        setp("head", dy=-.018 * cycle)
    elif clip == "walk":
        setp("chest", dy=.05 * math.cos(4 * math.pi * t))
        setp("fore_near", dx=.18 * cycle, dy=.12 * max(0, cycle), angle=5 * cycle)
        setp("fore_far", dx=-.18 * cycle, dy=.12 * max(0, -cycle), angle=-5 * cycle)
        setp("hind", dx=-.12 * cycle, dy=.10 * max(0, -cycle), angle=-4 * cycle)
        setp("head", dy=.03 * cycle, angle=-1.5 * cycle)
    elif clip == "sweep_windup":
        setp("chest", dx=.12 * t, angle=-2 * t)
        setp("fore_near", dx=.20 * t, dy=.68 * t, angle=-18 * t)
        setp("head", dy=.04 * t, angle=-5 * t)
    elif clip == "sweep_strike":
        # Gameplay's sweep impact is the first active tick, not the middle of the clip.
        stroke = math.cos(t * math.pi / 2)
        setp("chest", dx=-.24 * stroke, angle=2 * stroke)
        setp("fore_near", dx=-.65 * stroke, dy=.12 * stroke, angle=17 * stroke)
        setp("head", dx=-.12 * stroke, angle=2 * stroke)
    elif clip == "slam_windup":
        setp("chest", dy=.30 * t, angle=-4 * t)
        setp("fore_near", dy=.85 * t, angle=-12 * t)
        setp("fore_far", dy=.65 * t, angle=-8 * t)
        setp("head", dy=.20 * t, angle=-8 * t)
    elif clip == "slam_strike":
        # Raised hands belong to windup; active frame zero is already the ground contact.
        setp("chest", dy=-.18 * (1 - t), sy=1 - .05 * (1 - t))
        setp("head", dy=-.20 * (1 - t), angle=4 * (1 - t))
    elif clip == "leap_windup":
        setp("chest", dy=-.17 * t, sy=1 - .07 * t)
        setp("head", dy=-.20 * t, angle=4 * t)
        setp("fore_near", angle=7 * t)
        setp("hind", angle=-7 * t)
    elif clip == "leap_strike":
        # Actual height/travel comes from the game; only tuck/extend limbs here.
        setp("chest", sy=1 - .05 * s)
        setp("fore_near", dx=.08 * s, dy=.42 * s, angle=-16 * s)
        setp("fore_far", dy=.32 * s, angle=-12 * s)
        setp("hind", dy=.22 * s, angle=10 * s)
        setp("head", angle=-5 * s)
    elif clip == "recovery":
        setp("chest", dy=-.12 * (1 - t))
        setp("head", dy=-.16 * (1 - t), angle=5 * (1 - t))
    elif clip == "roar":
        setp("chest", dy=.12 * s, sx=1 + .025 * s)
        setp("head", dy=.26 * s, angle=-11 * s)
        setp("jaw", dy=-.16 * s, angle=5 * s)
        setp("ridge", dy=.10 * s)
    elif clip == "hit":
        setp("chest", dx=.10 * s, angle=-2 * s)
        setp("head", dx=.12 * s, dy=-.04 * s, angle=-4 * s)
    elif clip == "death":
        setp("root", sy=1 - .48 * t)
        setp("chest", dy=-.16 * t, angle=3 * t)
        setp("head", dy=-.35 * t, angle=10 * t)
        setp("fore_near", dx=-.22 * t, angle=12 * t)
        setp("fore_far", dx=-.12 * t, angle=8 * t)
    return p


def main():
    ART.mkdir(parents=True, exist_ok=True)
    OUT.mkdir(parents=True, exist_ok=True)
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    scene = bpy.context.scene
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 1
    scene.cycles.use_denoising = False
    scene.render.resolution_x = scene.render.resolution_y = SIZE
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.view_settings.view_transform = "Standard"
    scene.view_settings.look = "None"
    scene.render.fps = 24
    scene.world.color = (0, 0, 0)
    camera = bpy.data.objects.new("Fixed 2D bake camera", bpy.data.cameras.new("CutoutCamera"))
    scene.collection.objects.link(camera)
    camera.location = (0, 2.9, 10)
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = 8
    scene.camera = camera

    image = bpy.data.images.load(str(SOURCE))
    image.pack()
    mat = bpy.data.materials.new("Approved ink color and alpha - unlit 2D")
    mat.use_nodes = True
    nodes = mat.node_tree.nodes
    nodes.clear()
    tex = nodes.new("ShaderNodeTexImage")
    tex.image = image
    emission = nodes.new("ShaderNodeEmission")
    transparent = nodes.new("ShaderNodeBsdfTransparent")
    mix = nodes.new("ShaderNodeMixShader")
    output = nodes.new("ShaderNodeOutputMaterial")
    links = mat.node_tree.links
    links.new(tex.outputs["Color"], emission.inputs["Color"])
    links.new(tex.outputs["Alpha"], mix.inputs[0])
    links.new(transparent.outputs[0], mix.inputs[1])
    links.new(emission.outputs[0], mix.inputs[2])
    links.new(mix.outputs[0], output.inputs["Surface"])

    nx, ny = 96, 80
    verts = [point(x / nx, y / ny) for y in range(ny + 1) for x in range(nx + 1)]
    faces = [(y * (nx + 1) + x, y * (nx + 1) + x + 1,
              (y + 1) * (nx + 1) + x + 1, (y + 1) * (nx + 1) + x)
             for y in range(ny) for x in range(nx)]
    mesh = bpy.data.meshes.new("Skinned 2D ink canvas")
    mesh.from_pydata(verts, [], faces)
    mesh.update()
    obj = bpy.data.objects.new("Grizzly_Ink_Cutout", mesh)
    scene.collection.objects.link(obj)
    obj.data.materials.append(mat)
    uv = mesh.uv_layers.new(name="Approved artwork UV")
    for poly in mesh.polygons:
        for li in poly.loop_indices:
            vi = mesh.loops[li].vertex_index
            uv.data[li].uv = ((vi % (nx + 1)) / nx, (vi // (nx + 1)) / ny)

    arm = bpy.data.armatures.new("Grizzly_2D_Skeleton")
    rig = bpy.data.objects.new("Grizzly_2D_Rig", arm)
    scene.collection.objects.link(rig)
    bpy.context.view_layer.objects.active = rig
    rig.select_set(True)
    bpy.ops.object.mode_set(mode="EDIT")
    definitions = {
        "root": ((.5, 0), (.5, .12), None),
        "pelvis": ((.70, .37), (.70, .55), "root"),
        "chest": ((.48, .39), (.48, .64), "pelvis"),
        "head": ((.29, .47), (.24, .65), "chest"),
        "jaw": ((.19, .46), (.17, .40), "head"),
        "fore_near": ((.46, .39), (.44, .12), "chest"),
        "fore_far": ((.16, .36), (.12, .14), "chest"),
        "hind": ((.85, .40), (.88, .20), "pelvis"),
        "ridge": ((.59, .60), (.57, .85), "chest"),
    }
    for name, (head, tail, parent) in definitions.items():
        bone = arm.edit_bones.new(name)
        bone.head, bone.tail = point(*head), point(*tail)
        if parent:
            bone.parent = arm.edit_bones[parent]
    bpy.ops.object.mode_set(mode="OBJECT")
    fields = {"pelvis": (.71, .53, .35, .35, 1.3), "chest": (.48, .58, .3, .3, 1.8),
              "head": (.22, .55, .22, .21, 5), "jaw": (.16, .41, .11, .10, 2),
              "fore_near": (.43, .14, .16, .23, 6), "fore_far": (.11, .15, .13, .21, 6),
              "hind": (.88, .23, .16, .22, 5), "ridge": (.60, .84, .23, .14, 2)}
    groups = {name: obj.vertex_groups.new(name=name) for name in fields}
    for i in range(len(verts)):
        u, v = (i % (nx + 1)) / nx, (i // (nx + 1)) / ny
        weights = {name: strength * math.exp(-((u - cx) / sx) ** 2 - ((v - cy) / sy) ** 2)
                   for name, (cx, cy, sx, sy, strength) in fields.items()}
        total = sum(weights.values())
        for name, weight in weights.items():
            groups[name].add([i], weight / total, "REPLACE")
    obj.parent = rig
    modifier = obj.modifiers.new("Editable 2D bone deformation", "ARMATURE")
    modifier.object = rig
    rig.show_in_front = True
    rig.animation_data_create()
    actions = []
    for clip in CLIPS:
        action = bpy.data.actions.new("Grizzly_" + clip)
        action.use_fake_user = True
        rig.animation_data.action = action
        for f in range(8):
            t = f / (8 if clip in ("idle", "walk") else 7)
            values = pose(clip, t)
            for name, pb in rig.pose.bones.items():
                dx, dy, angle, sx, sy = values.get(name, (0, 0, 0, 1, 1))
                pb.location = pb.bone.matrix_local.to_3x3().inverted() @ Vector((dx, dy, 0))
                pb.rotation_mode = "XYZ"
                pb.rotation_euler = (0, 0, math.radians(angle))
                pb.scale = (sx, sy, 1)
                for data_path in ("location", "rotation_euler", "scale"):
                    pb.keyframe_insert(data_path=data_path, frame=1 + f * 3, group=name)
        actions.append(action)
    scene.frame_start, scene.frame_end = 1, 22
    rig.animation_data.action = actions[0]
    scene.frame_set(1)
    bpy.ops.wm.save_as_mainfile(filepath=str(ART / "Woodland_Grizzly_Cutout_v01.blend"))
    sheet = np.zeros((SIZE * len(CLIPS), SIZE * 8, 4), dtype=np.float32)
    summaries = []
    for row, (clip, action) in enumerate(zip(CLIPS, actions)):
        rig.animation_data.action = action
        first = None
        differences = []
        for f in range(8):
            scene.frame_set(1 + f * 3)
            path = ART / "Frames" / (clip + "_%02d.png" % f)
            path.parent.mkdir(exist_ok=True)
            scene.render.filepath = str(path)
            bpy.ops.render.render(write_still=True)
            bitmap = bpy.data.images.load(str(path), check_existing=False)
            pixels = np.empty(SIZE * SIZE * 4, dtype=np.float32)
            bitmap.pixels.foreach_get(pixels)
            pixels = pixels.reshape(SIZE, SIZE, 4)
            if first is None:
                first = pixels.copy()
            differences.append(int(np.count_nonzero(np.abs(pixels - first) > .04)))
            sheet[(len(CLIPS) - 1 - row) * SIZE:(len(CLIPS) - row) * SIZE,
                  f * SIZE:(f + 1) * SIZE] = pixels
            bpy.data.images.remove(bitmap)
        assert max(differences) > 100, "Static animation: " + clip
        summaries.append({"clip": clip, "changed_channels": differences})
        print("GRIZZLY_CLIP_READY", clip, flush=True)
    atlas = bpy.data.images.new("Grizzly 12 clips x 8 frames", width=SIZE * 8, height=SIZE * len(CLIPS), alpha=True)
    atlas.pixels.foreach_set(sheet.ravel())
    atlas.filepath_raw = str(OUT / "grizzly-cutout-v1.png")
    atlas.file_format = "PNG"
    atlas.save()
    manifest = {"version": 1, "representation": "2d_skinned_cutout", "source": str(SOURCE.relative_to(ROOT)),
                "frame_size": SIZE, "columns": 8, "rows": len(CLIPS), "bones": list(definitions),
                "mesh_vertices": len(verts), "clips": CLIPS, "frames_per_clip": 8,
                "directions": "front-left and mirrored front-right only; no authored rear view",
                "runtime_height_is_gameplay_owned": True, "validation": summaries}
    (ART / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    # Four columns of start/end poses for quick native render review.
    contact = np.zeros((SIZE * 6, SIZE * 4, 4), dtype=np.float32)
    for row in range(12):
        for j, f in enumerate((0, 7)):
            dest_y, dest_x = 5 - row // 2, (row % 2) * 2 + j
            contact[dest_y * SIZE:(dest_y + 1) * SIZE, dest_x * SIZE:(dest_x + 1) * SIZE] = sheet[
                (11 - row) * SIZE:(12 - row) * SIZE, f * SIZE:(f + 1) * SIZE]
    review = bpy.data.images.new("Start-end review", width=SIZE * 4, height=SIZE * 6, alpha=True)
    review.pixels.foreach_set(contact.ravel())
    review.filepath_raw = str(ART / "start-end-review.png")
    review.file_format = "PNG"
    review.save()
    print("GRIZZLY_EXPORT_COMPLETE", str(atlas.filepath_raw), flush=True)


if __name__ == "__main__":
    main()
