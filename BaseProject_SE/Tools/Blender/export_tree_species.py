"""Export banana/palm rest meshes and wind rigs; keep approved broadleaf/maps immutable.

Uses the existing Blender tree collection and approved shared bark/leaf maps. Fruit meshes
are deliberately excluded: runtime harvest slots remain the sole owner of visible fruit.
"""
import hashlib
import json
import math
from pathlib import Path
import struct
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import export_environment_meshes as geometry
from export_skeletal_pilot import trs, flat
from build_environment_materials import material, SETTINGS

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "Art/Blender/Trees_v01/Woodland_Banana_Palm_v01.blend"
ART = ROOT / "Art/Blender/TreeSpecies_v02"
MESH = ROOT / "SimpleGame/Assets/Models/Environment_v2"
SKIN = ROOT / "SimpleGame/Assets/Models/Environment_Skin_v1"
SPECS = (
    {"collection": "Tree_Banana", "file": "banana.sgmesh", "rig": "Banana_Wind_Rig",
     "triangles": 6000, "height": 1.02, "width": 1.10, "center_footprint": False, "triangulate_ngons": True},
    {"collection": "Tree_Palm", "file": "palm.sgmesh", "rig": "Palm_Wind_Rig",
     "triangles": 6000, "height": 1.12, "width": 1.10, "center_footprint": False, "triangulate_ngons": True},
)


def export(spec, scratch):
    scene = bpy.context.scene
    scene.frame_set(1)
    rig = bpy.data.objects[spec["rig"]]
    bones = []
    def visit(bone):
        bones.append(bone)
        for child in sorted(bone.children, key=lambda b: b.name):
            visit(child)
    roots = [b for b in rig.data.bones if not b.parent]
    if len(roots) != 1:
        raise RuntimeError("One root required")
    visit(roots[0])
    ids = {bone.name: i for i, bone in enumerate(bones)}
    if len(bones) > 32:
        raise RuntimeError("Shared palette limit exceeded")
    skin = {"bones": ids}
    asset = geometry.export_asset(spec, scratch, textured=True, skin=skin)
    scale = asset["scale_from_source"]
    rotation = Matrix(((1, 0, 0, 0), (0, 0, 1, 0), (0, -1, 0, 0), (0, 0, 0, 1)))
    basis = Matrix.Diagonal((scale, scale, scale, 1)) @ rotation
    normalize = basis @ Matrix.Translation(-Vector(asset["pivot_blender"]))
    inverse = basis.inverted()
    rest = [normalize @ rig.matrix_world @ b.matrix_local @ inverse for b in bones]
    parents = [ids[b.parent.name] if b.parent else -1 for b in bones]
    bind = [trs(rest[p].inverted() @ m if p >= 0 else m) for p, m in zip(parents, rest)]
    def pose(seconds):
        frame = 1 + seconds * 30
        scene.frame_set(int(math.floor(frame)), subframe=frame - math.floor(frame))
        evaluated = rig.evaluated_get(bpy.context.evaluated_depsgraph_get())
        return [normalize @ evaluated.matrix_world @ evaluated.pose.bones[b.name].matrix @ inverse
                for b in bones]
    frames = []
    for sample in range(121):
        world = pose(sample / 30)
        frames.append([trs(world[p].inverted() @ m if p >= 0 else m) for p, m in zip(parents, world)])
    checks = {
        "weights": all(abs(sum(w) - 1) < 1e-6 for _, w in skin["influences"]),
        "ground_fixed": all(all(j == 0 or w < 1e-7 for j, w in zip(*influence))
                            for row, influence in zip(skin["mesh_rows"], skin["influences"])
                            if row[1] < .001),
        "loop": all(abs(a - b) < 2e-5 for pa, pb in zip(frames[0], frames[-1]) for a, b in zip(pa, pb)),
        "root_fixed": all(max(abs(a - b) for a, b in zip(frame[0], bind[0])) < 2e-5 for frame in frames),
        "motion": any(abs(a - b) > .005 for frame in frames for pa, pb in zip(frame, bind)
                      for a, b in zip(pa, pb)),
        "material_layers": asset["material_layers"] == [0, 1],
    }
    if not all(checks.values()):
        raise RuntimeError(repr(checks))
    payload = bytearray()
    for bone, parent, value in zip(bones, parents, bind):
        name = bone.name.encode("ascii")
        if len(name) > 31:
            raise RuntimeError("Bone name too long")
        payload.extend(struct.pack("<i32s10f", parent, name, *value))
    for joints, weights in skin["influences"]:
        payload.extend(struct.pack("<4B4f", *joints, *weights))
    for frame in frames:
        for value in frame:
            payload.extend(struct.pack("<10f", *value))
    header = struct.pack("<8sIIIIffQIIQQ", b"SGSKIN1\0", 1, len(bones), len(skin["influences"]),
                         121, 30., 4., skin["checksum"], len(payload), 0, geometry.checksum(payload), 0)
    stem = Path(spec["file"]).stem
    (SKIN / (stem + ".sgskin")).write_bytes(header + payload)
    references = [(seconds, i, flat(m @ rest[i].inverted()))
                  for seconds in (0., .25, 1., 1.125, 3.9, 4.) for i, m in enumerate(pose(seconds))]
    (ART / (stem + "_reference.tsv")).write_text("\n".join(
        " ".join(str(v) for v in (time, index, *m)) for time, index, m in references) + "\n", encoding="ascii")
    asset.update(bones=len(bones), frames=121, duration_seconds=4, checks=checks,
                 mesh_checksum=hex(skin["checksum"]), skin_bytes=len(header) + len(payload))
    return asset


def main():
    for folder in (ART, ART / "Renders", MESH, SKIN):
        folder.mkdir(parents=True, exist_ok=True)
    source_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    def enable(layer):
        layer.exclude = layer.hide_viewport = False
        for child in layer.children:
            enable(child)
    enable(bpy.context.view_layer.layer_collection)
    # Keep the original lineup intact; only the new runtime-authoring copy omits decorative fruit.
    omitted = []
    for obj in list(bpy.data.objects):
        if obj.get("world_attached_fruit") or obj.name in {"Banana_Fruit_Stalk", "Banana_Flower_Bud"}:
            omitted.append(obj.name)
            bpy.data.objects.remove(obj, do_unlink=True)
    # Keep green blades/midribs untouched; recolor only the fibrous stem and wrapped base.
    brown_parts = []
    for obj in bpy.data.collections["Tree_Banana"].objects:
        if obj.type != "MESH" or not (obj.name == "Banana_Pseudostem" or
                                      obj.name.startswith(("Banana_Sheath_", "Banana_Base_Sheath_"))):
            continue
        color = obj.data.color_attributes["Color"]
        for entry in color.data:
            # Vertex colors are linear. Preserve the authored local shading while matching bark warmth.
            old = entry.color
            shade = max(.85, min(1.15, old[0] / .2234))
            entry.color = (.258 * shade, .111 * shade, .043 * shade, 1.)
        brown_parts.append(obj.name)
    # Anchor the ground-contact vertices exactly, rather than allowing a tiny crown influence.
    for spec in SPECS:
        for obj in bpy.data.collections[spec["collection"]].objects:
            if obj.type != "MESH":
                continue
            root = obj.vertex_groups.get("root") or obj.vertex_groups.new(name="root")
            for vertex in obj.data.vertices:
                if (obj.matrix_world @ vertex.co).z <= .20:
                    for group in obj.vertex_groups:
                        group.remove([vertex.index])
                    root.add([vertex.index], 1., "REPLACE")
                    obj.data.attributes["sway_weight"].data[vertex.index].value = 0
    for kind in ("Bark", "Leaf"):
        authored = {}
        for channel in ("BaseColor", "Height", "Roughness", "NormalGL"):
            path = ROOT / "Art/Blender/MaterialPilot_v03/Textures" / (kind + "_" + channel + ".png")
            bitmap = bpy.data.images.load(str(path), check_existing=False)
            bitmap.name = kind + "_Species_" + channel
            bitmap.colorspace_settings.name = "sRGB" if channel == "BaseColor" else "Non-Color"
            bitmap.pack()
            authored[channel] = bitmap
        for mat in list(bpy.data.materials):
            if mat.use_nodes and any(n.type == "TEX_IMAGE" and n.image and
                                      n.image.name == kind + "_BaseColor" for n in mat.node_tree.nodes):
                material(mat, authored, SETTINGS[("Bark", "Leaf").index(kind)])
    geometry.OUTPUT = MESH
    scratch = bpy.data.collections.new("Species_Export_Temporary_NOT_SAVED")
    bpy.context.scene.collection.children.link(scratch)
    assets = [export(spec, scratch) for spec in SPECS]
    bpy.data.collections.remove(scratch)
    bpy.context.scene.frame_set(1)
    # Sources at origin are exported, collection instances still provide the editable preview layout.
    for spec in SPECS:
        bpy.context.view_layer.layer_collection.children[spec["collection"]].exclude = True
    bpy.context.view_layer.layer_collection.children["Tree_Broadleaf"].exclude = True
    bpy.context.preferences.filepaths.save_version = 0
    bpy.context.preferences.filepaths.file_preview_type = "NONE"
    bpy.ops.wm.save_as_mainfile(filepath=str(ART / "Banana_Palm_Runtime_v02.blend"))
    if hashlib.sha256(SOURCE.read_bytes()).hexdigest() != source_hash:
        raise RuntimeError("Original source changed")
    report = {"source": SOURCE.relative_to(ROOT).as_posix(), "source_sha256": source_hash,
              "assets": assets, "omitted_decorative_fruit": omitted,
              "banana_brown_stem_parts": sorted(brown_parts),
              "materials": "existing Environment_v2 Bark/Leaf shared maps; no new texture arrays",
              "gameplay_verified": False, "performance_verified": False}
    (ART / "manifest.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    (MESH / "tree_species_manifest.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    print("TREE_SPECIES_EXPORTED", json.dumps(report))


if __name__ == "__main__":
    main()
