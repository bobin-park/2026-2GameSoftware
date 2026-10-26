"""Material option 2: emphasize bark/stone relief without changing approved geometry/palette.

Uses installed Blender + bundled numpy, original v02 sources and immutable v1 geometry.
Writes a separate editable v03 .blend, 16 source maps, 8 channel-packed runtime PNGs,
bounded v2 meshes and a small checksummed material descriptor. No high-poly sculpt bake.
"""

import json
import math
from pathlib import Path
import struct
import sys

import bpy
import numpy as np

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_environment_meshes as geometry


ROOT = Path(__file__).resolve().parents[2]
ART = ROOT / "Art/Blender/MaterialPilot_v03"
RUNTIME = ROOT / "SimpleGame/Assets/Models/Environment_v2"
KINDS = ("Bark", "Leaf", "Stone", "Moss")
SIZE = 1024
# normal strength, extra height-gradient scale (UV units), neutral color contrast, specular.
SETTINGS = ((1.0, .010, 1.25, .12), (.26, .0015, .55, .08),
            (1.15, .014, 1.35, .12), (.45, .004, .75, .04))


def pixels(image):
    if tuple(image.size) != (SIZE, SIZE):
        raise RuntimeError("Unexpected source image dimensions: " + image.name)
    array = np.empty(SIZE * SIZE * 4, dtype=np.float32)
    image.pixels.foreach_get(array)
    return array.reshape(SIZE, SIZE, 4)


def periodic(array):
    """Blend only the outer 6% to remove repeat-edge value discontinuities."""
    result = array.copy()
    band = SIZE // 16
    for axis in (1, 0):
        view = np.moveaxis(result, axis, 0)
        target = (view[0].copy() + view[-1].copy()) * .5
        left, right = target - view[0].copy(), target - view[-1].copy()
        for i in range(band):
            t = 1 - i / (band - 1)
            weight = t * t * (3 - 2 * t)
            view[i] += left * weight
            view[-1 - i] += right * weight
    return result


def tile_noise(cells, seed):
    rng = np.random.default_rng(seed)
    values = rng.uniform(-1, 1, (cells, cells))
    y, x = np.mgrid[0:SIZE, 0:SIZE] * (cells / (SIZE - 1))
    ix, iy = np.floor(x).astype(int), np.floor(y).astype(int)
    fx, fy = x - ix, y - iy
    fx, fy = fx * fx * (3 - 2 * fx), fy * fy * (3 - 2 * fy)
    a = values[iy % cells, ix % cells] * (1 - fx) + values[iy % cells, (ix + 1) % cells] * fx
    b = values[(iy + 1) % cells, ix % cells] * (1 - fx) + values[(iy + 1) % cells, (ix + 1) % cells] * fx
    return a * (1 - fy) + b * fy


def image(name, values, path, non_color=False):
    result = bpy.data.images.new(name, width=SIZE, height=SIZE, alpha=True)
    result.alpha_mode = "CHANNEL_PACKED"  # Roughness/height are data, not coverage or premultiplication.
    result.colorspace_settings.name = "Non-Color" if non_color else "sRGB"
    rgba = np.ones((SIZE, SIZE, 4), dtype=np.float32)
    rgba[:, :, :values.shape[2]] = values
    if not non_color:
        # Image.save writes generated pixel values verbatim. Encode RGB explicitly so GL_SRGB8
        # and Blender's file-image texture node both decode neutral .735 sRGB to .5 linear.
        rgb = rgba[:, :, :3]
        rgba[:, :, :3] = np.where(rgb <= .0031308, rgb * 12.92, 1.055 * rgb ** (1 / 2.4) - .055)
    result.pixels.foreach_set(np.clip(rgba, 0, 1).ravel())
    result.filepath_raw = str(path)
    result.file_format = "PNG"
    result.save()
    bpy.data.images.remove(result)
    result = bpy.data.images.load(str(path), check_existing=False)
    result.name = name
    result.alpha_mode = "CHANNEL_PACKED"
    result.colorspace_settings.name = "Non-Color" if non_color else "sRGB"
    result.pack()
    return result


def maps(kind, index):
    source = {label: pixels(bpy.data.images[kind + "_" + label])
              for label in ("BaseColor", "Height", "Roughness")}
    rgb = source["BaseColor"][:, :, :3]
    height = source["Height"][:, :, 0]
    rough = source["Roughness"][:, :, 0]
    if kind != "Leaf":
        rgb, height, rough = periodic(rgb), periodic(height), periodic(rough)
    # Contrast around the original mean. The neutral .5 color map retains vertex-color hue/brightness.
    rgb = np.clip(rgb / rgb.mean(axis=(0, 1), keepdims=True, dtype=np.float64) * .5, .275, .725)
    contrast = {"Bark": 1.35, "Leaf": 1.0, "Stone": 1.6, "Moss": 1.15}[kind]
    height = np.clip((height - height.mean()) * contrast + .5, .02, .98)
    if kind == "Stone":
        # Continuous relief, not derivatives of the quantized v02 8-bit height image: amplified
        # quantization steps would otherwise form artificial contour/woodgrain stripes.
        y, x = np.mgrid[0:SIZE, 0:SIZE] / (SIZE - 1)
        flow = x * 2 + y + .12 * tile_noise(5, 2600)
        cracks = np.exp(-(np.sin(flow * math.tau) / .055) ** 2)
        height = (.5 + .035 * tile_noise(5, 2601) + .018 * tile_noise(13, 2602)
                  + .012 * tile_noise(32, 2603) + .006 * tile_noise(64, 2604) - .025 * cracks)
    elif kind != "Leaf":
        # Smooth subpixel stair steps before derivatives; retain the authored grooves/veins.
        for axis in (0, 1):
            height = (np.roll(height, -1, axis=axis) + 2 * height + np.roll(height, 1, axis=axis)) * .25
    dx = (np.roll(height, -1, axis=1) - np.roll(height, 1, axis=1)) * SIZE * .016
    dy = (np.roll(height, -1, axis=0) - np.roll(height, 1, axis=0)) * SIZE * .016
    normal = np.stack((-dx, -dy, np.ones_like(dx)), axis=2)
    normal /= np.linalg.norm(normal, axis=2, keepdims=True)
    normal = normal * .5 + .5
    folder = ART / "Textures"
    authored = {
        "BaseColor": image(kind + "_BaseColor_Emphasized", rgb, folder / (kind + "_BaseColor.png")),
        "Height": image(kind + "_Height_Emphasized", height[:, :, None].repeat(3, axis=2),
                        folder / (kind + "_Height.png"), True),
        "Roughness": image(kind + "_Roughness_Emphasized", rough[:, :, None].repeat(3, axis=2),
                           folder / (kind + "_Roughness.png"), True),
        "NormalGL": image(kind + "_NormalGL_Emphasized", normal,
                          folder / (kind + "_NormalGL.png"), True),
    }
    image(kind + "_Runtime_ColorRough", np.dstack((rgb, rough)),
          RUNTIME / (kind.lower() + "_color_rough.png"))
    image(kind + "_Runtime_NormalHeight", np.dstack((normal, height)),
          RUNTIME / (kind.lower() + "_normal_height.png"), True)
    return authored


def material(mat, authored, settings):
    """Authoring graph mirrors the runtime channels; Blender lighting remains a separate preview."""
    mat.use_nodes = True
    nodes, links = mat.node_tree.nodes, mat.node_tree.links
    nodes.clear()
    output = nodes.new("ShaderNodeOutputMaterial")
    output.location = (900, 100)
    bsdf = nodes.new("ShaderNodeBsdfPrincipled")
    bsdf.location = (640, 100)
    bsdf.inputs["Specular IOR Level"].default_value = settings[3]
    links.new(bsdf.outputs["BSDF"], output.inputs["Surface"])
    textures = {}
    for i, (label, bitmap) in enumerate(authored.items()):
        tex = nodes.new("ShaderNodeTexImage")
        tex.image, tex.label = bitmap, label
        tex.location = (-850, 420 - i * 240)
        tex.extension = "REPEAT"
        textures[label] = tex
    color = nodes.new("ShaderNodeVertexColor")
    color.layer_name = "Color"
    color.location = (-450, 650)
    subtract = nodes.new("ShaderNodeVectorMath")
    subtract.operation = "SUBTRACT"
    subtract.inputs[1].default_value = (.5, .5, .5)
    subtract.location = (-600, 400)
    links.new(textures["BaseColor"].outputs["Color"], subtract.inputs[0])
    scale = nodes.new("ShaderNodeVectorMath")
    scale.operation = "SCALE"
    scale.inputs[3].default_value = 2 * settings[2]
    scale.location = (-400, 400)
    links.new(subtract.outputs["Vector"], scale.inputs[0])
    offset = nodes.new("ShaderNodeVectorMath")
    offset.operation = "ADD"
    offset.inputs[1].default_value = (1, 1, 1)
    offset.location = (-200, 400)
    links.new(scale.outputs["Vector"], offset.inputs[0])
    tint = nodes.new("ShaderNodeVectorMath")
    tint.operation = "MULTIPLY"
    tint.location = (40, 450)
    links.new(offset.outputs["Vector"], tint.inputs[0])
    links.new(color.outputs["Color"], tint.inputs[1])
    links.new(tint.outputs["Vector"], bsdf.inputs["Base Color"])
    links.new(textures["Roughness"].outputs["Color"], bsdf.inputs["Roughness"])
    normal = nodes.new("ShaderNodeNormalMap")
    normal.inputs["Strength"].default_value = settings[0]
    normal.location = (-200, -250)
    links.new(textures["NormalGL"].outputs["Color"], normal.inputs["Color"])
    bump = nodes.new("ShaderNodeBump")
    bump.inputs["Strength"].default_value = .35 if settings[1] >= .01 else .12
    bump.inputs["Distance"].default_value = settings[1]
    bump.location = (250, -100)
    links.new(normal.outputs["Normal"], bump.inputs["Normal"])
    links.new(textures["Height"].outputs["Color"], bump.inputs["Height"])
    links.new(bump.outputs["Normal"], bsdf.inputs["Normal"])
    mat["runtime_layer"] = next(i for i, k in enumerate(KINDS)
                                if authored["BaseColor"].name.startswith(k + "_"))
    mat["runtime_parameters"] = list(settings)


def main():
    (ART / "Textures").mkdir(parents=True, exist_ok=True)
    RUNTIME.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.open_mainfile(filepath=str(geometry.SOURCE))
    bpy.context.scene.frame_set(1)
    originals = {}
    for mat in bpy.data.materials:
        if not mat.use_nodes:
            continue
        kinds = [kind for kind in KINDS if any(node.type == "TEX_IMAGE" and node.image and
                 node.image.name == kind + "_BaseColor" for node in mat.node_tree.nodes)]
        if len(kinds) == 1:
            originals.setdefault(kinds[0], []).append(mat)
    for index, kind in enumerate(KINDS):
        authored = maps(kind, index)
        if not originals.get(kind):
            raise RuntimeError("Missing source material " + kind)
        for mat in originals[kind]:
            material(mat, authored, SETTINGS[index])
    geometry.OUTPUT = RUNTIME
    scratch = bpy.data.collections.new("Runtime_Export_Temporary_NOT_SAVED")
    bpy.context.scene.collection.children.link(scratch)
    assets = [geometry.export_asset(spec, scratch, textured=True) for spec in geometry.ASSETS]
    bpy.data.collections.remove(scratch)
    payload = b"".join(struct.pack("<4f", *row) for row in SETTINGS)
    header = struct.pack("<8sIIIIQ", b"SGMAT1\0\0", 1, SIZE, 4, len(payload), geometry.checksum(payload))
    (RUNTIME / "material_settings.sgmat").write_bytes(header + payload)
    bpy.context.scene["material_option"] = "2: emphasized bark and stone relief; approved shape/palette retained"
    bpy.context.scene["runtime_scope"] = "Environment v2 UV/tangent/material maps; skin/clip playback is still pending"
    # Remove unused copies from this new source only; do not delete any existing files.
    for bitmap in list(bpy.data.images):
        if bitmap.users == 0 and any(bitmap.name.startswith(kind + "_") for kind in KINDS):
            bpy.data.images.remove(bitmap)
    # Authoring source is a new file; never overwrite v02 or its packed maps.
    bpy.context.preferences.filepaths.file_preview_type = "NONE"
    bpy.context.preferences.filepaths.save_version = 0
    bpy.ops.wm.save_as_mainfile(filepath=str(ART / "Forest_Materials_Emphasized_v03.blend"))
    manifest = {
        "format": "SGMESH1", "version": 2, "stride_bytes": 68,
        "attributes": ["position3", "normal3", "display_rgb3", "sway1", "uv2", "tangent_xyz_sign4", "material_layer1"],
        "source": geometry.SOURCE.relative_to(ROOT).as_posix(),
        "art_source": (ART / "Forest_Materials_Emphasized_v03.blend").relative_to(ROOT).as_posix(),
        "blender": bpy.app.version_string, "material_option": 2,
        "layers": [{"index": i, "name": kind, "settings": list(SETTINGS[i])} for i, kind in enumerate(KINDS)],
        "textures": {"size": SIZE, "color_rough": "sRGB RGB neutral .5; linear roughness alpha",
                     "normal_height": "Non-Color tangent +Y normal RGB; linear height alpha",
                     "alpha": "channel packed, never premultiplied", "repeat": True,
                     "gpu_arrays": 2, "mipmaps": True, "normal_origin": "height derivatives, not high-poly bake"},
        "target": {"width": 1920, "height": 1080, "fps_goal": 60, "performance_verified": False},
        "geometry_changed_from_v1": False, "runtime_skinning": False, "assets": assets,
    }
    (RUNTIME / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    (ART / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print("ENVIRONMENT_MATERIALS_EXPORTED", json.dumps(manifest))


if __name__ == "__main__":
    main()
