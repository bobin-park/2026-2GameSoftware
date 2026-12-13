"""Render the inventory atlas from the game's meshes with Blender Workbench."""
import struct
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

import bpy
import numpy as np
from mathutils import Vector


ROOT = Path(__file__).resolve().parents[2] / "SimpleGame/Assets"
SIZE = 128
COLUMNS = 8
ROWS = 11
MESHES = {
    "Snail": "Food_v1/freshwater-snail",
    "Banana": "Food_v1/banana", "Seaweed": "Food_v1/seaweed", "Coconut": "Food_v1/coconut",
    "Stone": "Environment_v1/moss_rock", "Pickaxe": "Tools_v1/pickaxe", "Axe": "Tools_v1/axe",
    "WinterCoat": "Winter_v1/winter-coat", "Umbrella": "Weather_v1/umbrella",
    "IceBag": "Weather_v1/ice-bag", "ClimateHerb": "Gatherables_v1/plant-fiber",
    "Torch": "Torch_v1/torch", "CampfireKit": "Environment_v1/campfire",
    "RoastedBanana": "Food_v1/banana", "WinterFur": "Winter_v1/winter-fur",
    "PlantFiber": "Gatherables_v1/plant-fiber", "Twig": "TreeDrops_v1/twig",
    "Clay": "Gatherables_v1/clay", "Mushroom": "Gatherables_v1/mushroom",
    "Resin": "TreeDrops_v1/resin", "Rope": "Crafting_v1/rope",
    "FiberBag": "Crafting_v1/fiber-bag", "ClayPot": "Crafting_v1/clay-pot",
    "DryingRackKit": "Crafting_v1/drying-rack", "RainCover": "Crafting_v1/rain-cover",
    "MushroomSoup": "Food_v1/mushroom-soup", "BananaSkewer": "Food_v1/banana-skewer",
    "TrailRation": "Food_v1/trail-ration", "FruitMeal": "Food_v1/fruit-meal",
    "WarmMeal": "Food_v1/warm-meal", "PicnicWrap": "Food_v1/picnic-wrap",
    "CoconutTreat": "Food_v1/coconut-treat",
    "StorageKit": "Environment_v2/storage-chest",
    "CookingKit": "Environment_v2/cooking-station",
    "GardenKit": "Environment_v2/garden-bed",
    "HerbalPoultice": "Environment_v2/herbal-poultice",
    "FieldNotebook": "Environment_v2/field-notebook",
    "HoneyDrop": "Environment_v2/honey-drop",
    "VenomSac": "Environment_v2/venom-sac",
    "PillbugShell": "Environment_v2/pillbug-shell",
    "HoneySkewer": "Environment_v2/honey-skewer",
    "VenomSpear": "Environment_v2/venom-spear",
    "ShellVest": "Environment_v2/shell-vest",
    "NightFlower": "Environment_v1/night-flower",
    "WoodTile": "Environment_v2/decor-wood-tile",
    "MarbleTile": "Environment_v2/decor-marble-tile",
    "StoneTile": "Environment_v2/decor-stone-tile",
    "WoodFence": "Environment_v2/decor-wood-fence",
    "StoneFence": "Environment_v2/decor-stone-fence",
    "WovenFence": "Environment_v2/decor-woven-fence",
    "Bed": "Environment_v2/decor-bed",
    "Tent": "Environment_v2/decor-tent",
    "SleepingBag": "Environment_v2/decor-sleeping-bag",
    "Bucket": "Environment_v2/bucket", "WaterBucket": "Environment_v2/water-bucket",
    "NightFlowerTea": "Environment_v2/night-flower-tea",
    "HoneyNightFlowerTea": "Environment_v2/night-flower-tea",
    "ResinTorch": "Torch_v1/torch",
    "WaxTorch": "Torch_v1/wax-torch",
    "MosaicTile": "Environment_v2/decor-mosaic-tile",
    "FlowerPot": "Environment_v2/decor-flower-pot",
    "ShellInlayTile": "Environment_v2/decor-shell-inlay-tile",
    "TealGlazedTile": "Environment_v2/decor-teal-glazed-tile",
    "WoodenShelf": "Environment_v2/decor-wooden-shelf",
    "WoodenGate": "Environment_v2/decor-wooden-gate",
    "Carrot": "Environment_v2/carrot-pulled",
    "LowCabinet": "Environment_v2/decor-low-cabinet",
    "WoodDiningTable": "Environment_v2/decor-wood-dining-table",
    "MarbleDiningTable": "Environment_v2/decor-marble-dining-table",
    "PearlDiningTable": "Environment_v2/decor-pearl-dining-table",
    "WoodenChair": "Environment_v2/decor-wooden-chair",
    "SingleSofa": "Environment_v2/decor-single-sofa",
    "DoubleSofa": "Environment_v2/decor-double-sofa",
    "RockingChair": "Environment_v2/decor-rocking-chair",
    "TeaTable": "Environment_v2/decor-tea-table",
    "BananaBoomerang": "Tools_v1/banana-boomerang",
    "Staff": "Tools_v1/staff",
    "CoconutBomb": "Tools_v1/coconut-bomb",
}


def imported_mesh(name):
    data = (ROOT / "Models" / (MESHES[name] + ".sgmesh")).read_bytes()
    magic, _, stride, count, length, _ = struct.unpack_from("<8sIIIIQ", data)
    assert magic == b"SGMESH1\0" and count % 3 == 0 and length == len(data) - 32
    rows = np.frombuffer(data, dtype="<f4", offset=32).reshape(count, stride // 4)
    points = rows[:, [0, 2, 1]].copy()
    points[:, 1] *= -1
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(points.tolist(), [], [(i, i + 1, i + 2) for i in range(0, count, 3)])
    mesh.update()
    if name in {"BananaBoomerang", "Staff", "CoconutBomb"}:
        normals = rows[:, [3, 5, 4]].copy()
        normals[:, 1] *= -1
        for polygon in mesh.polygons:
            polygon.use_smooth = True
        mesh.normals_split_custom_set(normals.tolist())
    colors = rows[:, 6:9]
    if name == "RoastedBanana":
        colors = colors * np.array([.83, .63, .37])
    elif name == "ResinTorch":
        colors = colors.copy()
        head = points[:, 2] > np.max(points[:, 2]) * .70
        colors[head] = colors[head] * .56 + np.array([.37, .18, .035])
    elif name == "HoneyNightFlowerTea":
        colors = colors.copy()
        tea_or_petals = (colors[:, 0] > colors[:, 1] * 1.10) & (colors[:, 2] > colors[:, 1] * 1.12)
        colors[tea_or_petals] = colors[tea_or_petals] * .35 + np.array([.61, .34, .065])
    rgba = np.ones((count, 4), dtype=np.float32)
    rgba[:, :3] = colors
    color = mesh.color_attributes.new(name="Pigment", type="BYTE_COLOR", domain="CORNER")
    color.data.foreach_set("color_srgb", rgba.ravel())
    mesh.color_attributes.active_color = color
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    return [obj]


def wood_resource():
    objects = []
    for y, z in [(-.13, .12), (.13, .12), (0, .34)]:
            bpy.ops.mesh.primitive_cylinder_add(vertices=12, radius=.12, depth=.72,
                                                location=(0, y, z), rotation=(0, 1.5708, 0))
            obj = bpy.context.object
            obj.color = (.29, .115, .036, 1)
            end = bpy.data.materials.get("Cut wood") or bpy.data.materials.new("Cut wood")
            end.diffuse_color = (.67, .38, .14, 1)
            bark = bpy.data.materials.get("Bark") or bpy.data.materials.new("Bark")
            bark.diffuse_color = obj.color
            obj.data.materials.append(bark)
            obj.data.materials.append(end)
            for face in obj.data.polygons:
                face.material_index = int(len(face.vertices) > 4)
            objects.append(obj)
    return objects


def render_glazed_tile(scene, objects):
    """Use softbox reflections so the glazed surface reads at icon size."""
    material = bpy.data.materials.new("Teal tile glaze")
    material.use_nodes = True
    nodes = material.node_tree.nodes
    pigment = nodes.new("ShaderNodeVertexColor")
    pigment.layer_name = "Pigment"
    surface = nodes.get("Principled BSDF")
    material.node_tree.links.new(pigment.outputs["Color"], surface.inputs["Base Color"])
    surface.inputs["Roughness"].default_value = .22
    surface.inputs["Coat Weight"].default_value = .58
    surface.inputs["Coat Roughness"].default_value = .14
    surface.inputs["IOR"].default_value = 1.47
    for obj in objects:
        obj.data.materials.append(material)

    lights = []
    for name, location, power, size, width in [
        ("Glaze strip", (-1.95, 2.52, 1.86), 55, 2.0, .19),
        ("Soft fill", (1.4, -2.4, 3.4), 195, 4.0, 4.0),
    ]:
        data = bpy.data.lights.new(name, "AREA")
        data.shape = "RECTANGLE"
        data.energy = power
        data.size = size
        data.size_y = width
        lamp = bpy.data.objects.new(name, data)
        scene.collection.objects.link(lamp)
        lamp.location = location
        lamp.rotation_euler = (-lamp.location).to_track_quat("-Z", "Y").to_euler()
        lights.append(lamp)

    scene.render.engine = "CYCLES"
    scene.cycles.samples = 24
    scene.cycles.use_denoising = True
    try:
        bpy.ops.render.render(write_still=True)
    finally:
        scene.render.engine = "BLENDER_WORKBENCH"
        for lamp in lights:
            bpy.data.objects.remove(lamp, do_unlink=True)


bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene
scene.render.engine = "BLENDER_WORKBENCH"
scene.render.film_transparent = True
scene.render.resolution_x = scene.render.resolution_y = SIZE
scene.render.resolution_percentage = 100
scene.view_settings.view_transform = "Standard"
shading = scene.display.shading
shading.light = "STUDIO"
shading.show_cavity = True
shading.cavity_type = "BOTH"
bpy.ops.object.camera_add()
camera = bpy.context.object
camera.data.type = "ORTHO"
scene.camera = camera
direction = Vector((1.6, -2.8, 1.8))
orientation = (-direction).to_track_quat("-Z", "Y")
camera.rotation_euler = orientation.to_euler()

header = (ROOT.parent / "HarvestableObject.h").read_text(encoding="utf-8-sig")
items = header.split("enum class ResourceItem", 1)[1].split("{", 1)[1].split("}", 1)[0]
items = [item.strip() for item in items.split(",") if item.strip() != "Count"]
assert len(items) <= COLUMNS * ROWS
names = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
atlas_path = ROOT / "UI/Items/item-model-icons-v1.png"
atlas = np.zeros((SIZE * ROWS, SIZE * COLUMNS, 4), dtype=np.float32)
if names:
    existing = bpy.data.images.load(str(atlas_path))
    width, height = existing.size
    assert width == SIZE * COLUMNS and height % SIZE == 0 and height <= SIZE * ROWS
    existing.pixels.foreach_get(atlas[-height:].ravel())
    bpy.data.images.remove(existing)
with TemporaryDirectory(dir=ROOT / "UI/Items") as folder:
    for name in names or (*MESHES, "Wood"):
        index = items.index(name)
        shading.color_type = "VERTEX" if name in MESHES else "MATERIAL"
        objects = imported_mesh(name) if name in MESHES else wood_resource()
        bpy.context.view_layer.update()
        points = [orientation.inverted() @ (obj.matrix_world @ Vector(corner))
                  for obj in objects for corner in obj.bound_box]
        low = Vector([min(p[i] for p in points) for i in range(3)])
        high = Vector([max(p[i] for p in points) for i in range(3)])
        target = orientation @ ((low + high) * .5)
        camera.location = target + direction
        camera.data.ortho_scale = max((high - low)[:2]) * 1.16
        path = str(Path(folder) / (name + ".png"))
        scene.render.filepath = path
        if name == "TealGlazedTile":
            render_glazed_tile(scene, objects)
        else:
            bpy.ops.render.render(write_still=True)
        image = bpy.data.images.load(path)
        pixels = np.empty(SIZE * SIZE * 4, dtype=np.float32)
        image.pixels.foreach_get(pixels)
        cell = pixels.reshape(SIZE, SIZE, 4)
        assert cell[:, :, 3].max() > .9 and cell[:, :, 3].min() == 0, name
        row, column = ROWS - 1 - index // COLUMNS, index % COLUMNS
        atlas[row * SIZE:(row + 1) * SIZE, column * SIZE:(column + 1) * SIZE] = cell
        bpy.data.images.remove(image)
        for obj in objects:
            bpy.data.objects.remove(obj, do_unlink=True)

image = bpy.data.images.new("Item model icons", width=SIZE * COLUMNS, height=SIZE * ROWS, alpha=True)
image.pixels.foreach_set(atlas.ravel())
image.filepath_raw = str(atlas_path)
image.file_format = "PNG"
image.save()
print("ITEM_MODEL_ICONS_OK", flush=True)
