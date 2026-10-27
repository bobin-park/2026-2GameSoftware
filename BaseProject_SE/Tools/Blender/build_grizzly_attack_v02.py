"""Combine approved redrawn attack keys and the existing cutout in native Blender.

No Python painting or invented optical-flow anatomy. Blender plates contain original RGBA,
UV crops, keyed positions and exposure. V1 authoring and runtime assets are preserved.
"""
import json
from pathlib import Path
import bpy
import numpy as np

ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "Art/Blender/GrizzlyCutout_v02"
OUT = ROOT / "SimpleGame/Assets/Sprites/Grizzly"
SOURCE = ROOT / "Art/Concept/Grizzly_AttackSheets_v01"
CLIPS = ["idle", "walk", "sweep_windup", "sweep_strike", "slam_windup", "slam_strike",
         "leap_windup", "leap_strike", "recovery", "roar", "hit", "death"]
SIZE = 256


def rgba(image):
    width, height = image.size
    pixels = np.empty(width * height * 4, dtype=np.float32)
    image.pixels.foreach_get(pixels)
    return pixels.reshape(height, width, 4)[::-1].copy()


def components(image):
    """Run-length connected components prevent unequal generated gutters slicing paws."""
    mask = rgba(image)[:, :, 3] > .9
    parents, records = [], []
    def root(index):
        while parents[index] != index:
            parents[index] = parents[parents[index]]
            index = parents[index]
        return index
    previous = []
    for y, row in enumerate(mask):
        changes = np.diff(np.r_[False, row, False].astype(np.int8))
        current = []
        for left, right in zip(np.where(changes == 1)[0], np.where(changes == -1)[0]):
            index = len(parents)
            parents.append(index)
            records.append((int(left), y, int(right), y + 1, int(right-left)))
            current.append((int(left), int(right), index))
        i = j = 0
        while i < len(previous) and j < len(current):
            a, b, old = previous[i]
            c, d, new = current[j]
            if b >= c and d >= a:
                parents[root(new)] = root(old)
            if b < d:
                i += 1
            else:
                j += 1
        previous = current
    totals = {}
    for i, (x0, y0, x1, y1, area) in enumerate(records):
        key = root(i)
        if key not in totals:
            totals[key] = [x0, y0, x1, y1, area]
        else:
            box = totals[key]
            box[:] = [min(box[0], x0), min(box[1], y0), max(box[2], x1), max(box[3], y1), box[4]+area]
    boxes = [(key, box[:4]) for key, box in totals.items() if box[4] > 3000]
    assert len(boxes) == 16, (image.name, "expected 16 isolated poses", boxes)
    boxes.sort(key=lambda item: (item[1][1] + item[1][3]) / 2)
    ordered = []
    for row in range(4):
        ordered.extend(sorted(boxes[row*4:(row+1)*4], key=lambda item: item[1][0]))
    indices = {key: index + 1 for index, (key, box) in enumerate(ordered)}
    labels = np.zeros(mask.shape, dtype=np.uint8)
    for i, (x0, y0, x1, y1, area) in enumerate(records):
        label = indices.get(root(i), 0)
        if label:
            labels[y0:y1, x0:x1] = label
    return [box for key, box in ordered], labels


def foot(box, mask):
    x0, y0, x1, y1 = box
    # Right planted foot is not displaced by a leftward attacking claw.
    cut_y = int(y0 + .78 * (y1-y0))
    cut_x = int(x0 + .55 * (x1-x0))
    yy, xx = np.where(mask[cut_y:y1, cut_x:x1])
    assert len(xx) > 5
    return float(np.median(xx) + cut_x), float(y1)


def plate(name, image, soft_alpha=False, labels=None):
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata([(-.5, 0, 0), (.5, 0, 0), (.5, 1, 0), (-.5, 1, 0)], [], [(0, 1, 2, 3)])
    mesh.update()
    uv = mesh.uv_layers.new(name="Pose image coordinates")
    for i, p in enumerate(((0, 0), (1, 0), (1, 1), (0, 1))):
        uv.data[i].uv = p
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    material = bpy.data.materials.new(name + " packed ink")
    material.use_nodes = True
    nodes = material.node_tree.nodes
    nodes.clear()
    texcoord = nodes.new("ShaderNodeTexCoord")
    multiply = nodes.new("ShaderNodeVectorMath")
    multiply.operation = "MULTIPLY"
    add = nodes.new("ShaderNodeVectorMath")
    add.operation = "ADD"
    texture = nodes.new("ShaderNodeTexImage")
    texture.image = image
    texture.extension = "CLIP"
    emission = nodes.new("ShaderNodeEmission")
    transparent = nodes.new("ShaderNodeBsdfTransparent")
    mix = nodes.new("ShaderNodeMixShader")
    output = nodes.new("ShaderNodeOutputMaterial")
    link = material.node_tree.links
    link.new(texcoord.outputs["UV"], multiply.inputs[0])
    link.new(multiply.outputs[0], add.inputs[0])
    link.new(add.outputs[0], texture.inputs[0])
    link.new(texture.outputs["Color"], emission.inputs[0])
    cell_socket = None
    if soft_alpha:
        alpha = nodes.new("ShaderNodeMapRange")
        alpha.inputs["From Min"].default_value = .78
        alpha.inputs["From Max"].default_value = .98
        alpha.clamp = True
        link.new(texture.outputs["Alpha"], alpha.inputs["Value"])
        # A crop rectangle alone can contain an adjacent pose's paw. Keep only its component.
        h, w = labels.shape
        stencil = bpy.data.images.new(name + " component IDs", width=w, height=h, alpha=True, float_buffer=True)
        stencil.colorspace_settings.name = "Non-Color"
        data = np.ones((h, w, 4), dtype=np.float32)
        data[:, :, :3] = labels[::-1, :, None] / 16
        stencil.pixels.foreach_set(data.ravel())
        stencil.pack()
        stencil_texture = nodes.new("ShaderNodeTexImage")
        stencil_texture.image = stencil
        stencil_texture.interpolation = "Closest"
        link.new(add.outputs[0], stencil_texture.inputs[0])
        compare = nodes.new("ShaderNodeMath")
        compare.operation = "COMPARE"
        compare.inputs[2].default_value = .01
        link.new(stencil_texture.outputs["Color"], compare.inputs[0])
        cell_socket = compare.inputs[1]
        masked = nodes.new("ShaderNodeMath")
        masked.operation = "MULTIPLY"
        link.new(alpha.outputs["Result"], masked.inputs[0])
        link.new(compare.outputs[0], masked.inputs[1])
        link.new(masked.outputs[0], mix.inputs[0])
    else:
        link.new(texture.outputs["Alpha"], mix.inputs[0])
    link.new(transparent.outputs[0], mix.inputs[1])
    link.new(emission.outputs[0], mix.inputs[2])
    link.new(mix.outputs[0], output.inputs[0])
    obj.data.materials.append(material)
    return obj, multiply.inputs[1], add.inputs[1], cell_socket


def configure(item, bounds, uv, frame, index=0):
    obj, multiplier, offset, cell_socket = item
    x, y, width, height = bounds
    obj.location = (x, y, 0)
    obj.scale = (width, height, 1)
    multiplier.default_value = (uv[2]-uv[0], uv[3]-uv[1], 1)
    offset.default_value = (uv[0], uv[1], 0)
    for path in ("location", "scale", "hide_render"):
        obj.keyframe_insert(data_path=path, frame=frame)
    for socket in (multiplier, offset):
        socket.keyframe_insert(data_path="default_value", frame=frame)
    if cell_socket:
        cell_socket.default_value = (index + 1) / 16
        cell_socket.keyframe_insert(data_path="default_value", frame=frame)


def main():
    ART.mkdir(parents=True, exist_ok=True)
    (ART / "Frames").mkdir(exist_ok=True)
    bpy.ops.wm.open_mainfile(filepath=str(ROOT / "Art/Blender/GrizzlyCutout_v01/Woodland_Grizzly_Cutout_v01.blend"))
    for obj in bpy.context.scene.objects:
        if obj.type == "MESH":
            obj.hide_render = True
    scene = bpy.context.scene
    scene.camera.location = (-.8, 5, 10)
    scene.camera.data.ortho_scale = 12
    scene.render.resolution_x = scene.render.resolution_y = SIZE
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.fps = 8
    old = bpy.data.images.load(str(OUT / "grizzly-cutout-v1.png"))
    old.pack()
    old_pixels = rgba(old)
    idle = old_pixels[:SIZE, :SIZE]
    yy, xx = np.where(idle[:, :, 3] > .9)
    neutral_width = (int(xx.max())-int(xx.min())+1) * 8 / SIZE
    old_box = [int(xx.min()), int(yy.min()), int(xx.max())+1, int(yy.max())+1]
    target_x_px, target_y_px = foot(old_box, idle[:, :, 3] > .9)
    target_x = target_x_px / SIZE * 8 - 4
    target_y = (1 - target_y_px / SIZE) * 8 - 1.1
    base = plate("V1 skinned pose bake", old)
    sources = {}
    for name in ("sweep", "slam"):
        image = bpy.data.images.load(str(SOURCE / (name + "-sequence-v1.png")))
        image.pack()
        boxes, labels = components(image)
        scale = neutral_width / (boxes[0][2]-boxes[0][0])
        sources[name] = (plate("Redrawn " + name + " poses", image, True, labels), boxes, labels, scale, image)
    items = [base] + [info[0] for info in sources.values()]
    sheet = np.zeros((SIZE * 12, SIZE * 8, 4), dtype=np.float32)
    results = []
    for row, clip in enumerate(CLIPS):
        first = None
        changes = []
        for f in range(8):
            frame = row * 8 + f + 1
            scene.frame_set(frame)
            for item in items:
                item[0].hide_render = True
            if row in (2, 3, 4, 5):
                key = "sweep" if row < 4 else "slam"
                item, boxes, labels, scale, image = sources[key]
                index = f + (8 if row % 2 else 0)
                box = boxes[index]
                fx, fy = foot(box, labels == index + 1)
                x0, y0, x1, y1 = box
                # Native Blender image crop and opacity range remove the generated outer haze.
                width, height = (x1-x0)*scale, (y1-y0)*scale
                center_x = target_x + ((x0+x1)*.5-fx)*scale
                bottom_y = target_y + (fy-y1)*scale
                uv = (x0/image.size[0], 1-y1/image.size[1], x1/image.size[0], 1-y0/image.size[1])
                bounds = (center_x, bottom_y, width, height)
            else:
                index = 0
                item = base
                bounds = (0, -1.1, 8, 8)
                uv = (f/8, 1-(row+1)/12, (f+1)/8, 1-row/12)
            item[0].hide_render = False
            configure(item, bounds, uv, frame, index)
            for other in items:
                if other is not item:
                    other[0].keyframe_insert(data_path="hide_render", frame=frame)
            path = ART / "Frames" / (clip + "_%02d.png" % f)
            scene.render.filepath = str(path)
            bpy.ops.render.render(write_still=True)
            bitmap = bpy.data.images.load(str(path), check_existing=False)
            pixels = rgba(bitmap)[::-1].copy()
            bpy.data.images.remove(bitmap)
            alpha_y, alpha_x = np.where(pixels[:, :, 3] > .5)
            assert len(alpha_x) > 300, (clip, f)
            box = [int(alpha_x.min()), int(alpha_y.min()), int(alpha_x.max()), int(alpha_y.max())]
            assert min(box[:2]) > 1 and max(box[2:]) < 254, (clip, f, "clipped", box)
            if first is None:
                first = pixels.copy()
            changes.append(int(np.count_nonzero(np.abs(pixels-first) > .04)))
            sheet[(11-row)*SIZE:(12-row)*SIZE, f*SIZE:(f+1)*SIZE] = pixels
            if row == 0 and f == 0:
                anchor_uv = box[1] / SIZE
        assert max(changes) > 50, (clip, "static")
        results.append({"clip": clip, "changed_channels": changes})
        print("GRIZZLY_V2_CLIP", clip, flush=True)
    # Keep image-cell sampling stepped between keys in the editable Blender flipbook.
    for action in bpy.data.actions:
        for layer in action.layers:
            for strip in layer.strips:
                for bag in strip.channelbags:
                    for curve in bag.fcurves:
                        for key in curve.keyframe_points:
                            key.interpolation = "CONSTANT"
    scene.frame_start, scene.frame_end = 1, 96
    scene.frame_set(1)
    bpy.ops.wm.save_as_mainfile(filepath=str(ART / "Woodland_Grizzly_Attack_v02.blend"))
    atlas = bpy.data.images.new("Attack v2 fixed canvas", width=2048, height=3072, alpha=True)
    atlas.pixels.foreach_set(sheet.ravel())
    atlas.filepath_raw = str(OUT / "grizzly-cutout-v2.png")
    atlas.file_format = "PNG"
    atlas.save()
    metadata = {"version": 2, "layout": [8, 12, 256], "clips": CLIPS,
                "world_quad_size": 11.4, "left_facing_horizontal_offset": -.76,
                "foot_uv": anchor_uv, "attack_source_keys": 32,
                "canvas_ortho": 12, "camera_center": [-.8, 5],
                "representation": "v1 skinned bake plus redrawn stepped attack plates",
                "validation": results}
    (ART / "manifest.json").write_text(json.dumps(metadata, indent=2), encoding="utf-8")
    print("GRIZZLY_V2_READY", json.dumps({k:v for k,v in metadata.items() if k != "validation"}), flush=True)


if __name__ == "__main__":
    main()
