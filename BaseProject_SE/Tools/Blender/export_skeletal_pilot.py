"""Export the existing 11-bone wind rig, rigid TRS samples and four-weight skin sidecar.

Does not save/change the approved .blend, geometry or maps. Requires installed Blender only.
Golden skin matrices are taken directly from Blender pose bones, not the runtime sampler.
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

ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "Art/Blender/MaterialPilot_v03/Forest_Materials_Emphasized_v03.blend"
OUTPUT = ROOT / "SimpleGame/Assets/Models/Environment_Skin_v1"
REPORT_FOLDER = ROOT / "Art/Blender/SkeletonImport_v01"


def trs(matrix):
    position, quaternion, scale = matrix.decompose()
    quaternion.normalize()
    rebuilt = Matrix.LocRotScale(position, quaternion, scale)
    if max(abs(matrix[r][c] - rebuilt[r][c]) for r in range(4) for c in range(4)) > 2e-5:
        raise RuntimeError("Bone shear is not supported by the v1 TRS clip")
    if max(abs(v - 1) for v in scale) > 1e-4:
        raise RuntimeError("v1 pilot requires unit bone scales")
    return (*position, quaternion.x, quaternion.y, quaternion.z, quaternion.w, *scale)


def flat(matrix):
    return tuple(matrix[r][c] for c in range(4) for r in range(4))


def main():
    OUTPUT.mkdir(parents=True, exist_ok=True)
    REPORT_FOLDER.mkdir(parents=True, exist_ok=True)
    source_hash = hashlib.sha256(SOURCE.read_bytes()).hexdigest()
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    def enable(collection):
        collection.exclude = False
        collection.hide_viewport = False
        for child in collection.children:
            enable(child)
    enable(bpy.context.view_layer.layer_collection)
    scene = bpy.context.scene
    scene.frame_set(1)
    rig = bpy.data.objects["Broadleaf_v02_Wind_Rig"]
    bones = []
    def append(bone):
        bones.append(bone)
        for child in sorted(bone.children, key=lambda b: b.name):
            append(child)
    roots = [bone for bone in rig.data.bones if not bone.parent]
    if len(roots) != 1:
        raise RuntimeError("Exactly one skeleton root is required")
    append(roots[0])
    if len(bones) != 11:
        raise RuntimeError("Unexpected pilot bone count")
    bone_ids = {bone.name: i for i, bone in enumerate(bones)}
    scratch = bpy.data.collections.new("Skin_Export_Temporary_NOT_SAVED")
    scene.collection.children.link(scratch)
    skin = {"bones": bone_ids}
    spec = geometry.ASSETS[0]
    asset = geometry.export_asset(spec, scratch, textured=True, skin=skin, write_mesh=False)
    bpy.data.collections.remove(scratch)
    original = (ROOT / "SimpleGame/Assets/Models/Environment_v2/broadleaf.sgmesh").read_bytes()
    expected_hash = struct.unpack_from("<Q", original, 24)[0]
    if skin["checksum"] != expected_hash or len(skin["mesh_rows"]) != (len(original) - 32) // 68:
        raise RuntimeError("Approved v2 mesh and skin export do not match; rebuild materials first")
    pivot = Vector(asset["pivot_blender"])
    scale = asset["scale_from_source"]
    rotation = Matrix(((1, 0, 0, 0), (0, 0, 1, 0), (0, -1, 0, 0), (0, 0, 0, 1)))
    basis = Matrix.Diagonal((scale, scale, scale, 1)) @ rotation
    normalize = basis @ Matrix.Translation(-pivot)
    inverse_basis = basis.inverted()
    rest = [normalize @ rig.matrix_world @ bone.matrix_local @ inverse_basis for bone in bones]
    parents = [bone_ids[bone.parent.name] if bone.parent else -1 for bone in bones]
    bind = [trs(rest[parent].inverted() @ matrix if parent >= 0 else matrix)
            for parent, matrix in zip(parents, rest)]
    def pose_world(seconds):
        frame = 1 + seconds * 30
        scene.frame_set(int(math.floor(frame)), subframe=frame - math.floor(frame))
        evaluated = rig.evaluated_get(bpy.context.evaluated_depsgraph_get())
        return [normalize @ evaluated.matrix_world @ evaluated.pose.bones[bone.name].matrix @ inverse_basis
                for bone in bones]
    frames = []
    for sample in range(121):
        world = pose_world(sample / 30)
        frames.append([trs(world[parent].inverted() @ matrix if parent >= 0 else matrix)
                       for parent, matrix in zip(parents, world)])
    payload = bytearray()
    for bone, parent, pose in zip(bones, parents, bind):
        name = bone.name.encode("ascii")
        if len(name) > 31:
            raise RuntimeError("Bone ID exceeds sidecar limit")
        payload.extend(struct.pack("<i32s10f", parent, name, *pose))
    for joints, weights in skin["influences"]:
        payload.extend(struct.pack("<4B4f", *joints, *weights))
    for frame in frames:
        for pose in frame:
            payload.extend(struct.pack("<10f", *pose))
    header = struct.pack("<8sIIIIffQIIQQ", b"SGSKIN1\0", 1, len(bones), len(skin["influences"]),
                         121, 30., 4., expected_hash, len(payload), 0, geometry.checksum(payload), 0)
    # Independent reference matrices from Blender at integer and subframe times.
    references = []
    for seconds in (0., .25, .5, 1., 1.125, 2., 3.9, 4.):
        for i, world in enumerate(pose_world(seconds)):
            references.append((seconds, i, flat(world @ rest[i].inverted())))
    (REPORT_FOLDER / "reference.tsv").write_text("\n".join(
        " ".join(str(v) for v in (time, index, *matrix)) for time, index, matrix in references) + "\n",
        encoding="ascii")
    checks = {
        "approved_mesh_matches": True,
        "source_unchanged": hashlib.sha256(SOURCE.read_bytes()).hexdigest() == source_hash,
        "normalized_weights": all(abs(sum(w) - 1) < 1e-6 for _, w in skin["influences"]),
        "root_ground": all(all(j == 0 or w < 1e-7 for j, w in zip(*influence))
                           for row, influence in zip(skin["mesh_rows"], skin["influences"]) if row[1] < .01),
        "closed_loop": all(abs(a - b) < 2e-5 for pa, pb in zip(frames[0], frames[-1]) for a, b in zip(pa, pb)),
        "root_fixed": all(max(abs(v - e) for v, e in zip(frame[0], bind[0])) < 2e-5 for frame in frames),
        "bone_motion_present": any(abs(v - e) > .005 for frame in frames for pose, rest_pose in zip(frame, bind)
                                   for v, e in zip(pose, rest_pose)),
    }
    if not all(checks.values()):
        raise RuntimeError("Skeletal export checks failed: " + repr(checks))
    (OUTPUT / "broadleaf.sgskin").write_bytes(header + payload)
    manifest = {"format": "SGSKIN1", "version": 1, "source": SOURCE.relative_to(ROOT).as_posix(),
                "source_sha256": source_hash, "mesh_checksum": hex(expected_hash), "bones": bone_ids,
                "vertices": len(skin["influences"]), "frames": 121, "fps": 30, "duration_seconds": 4,
                "file_bytes": 64 + len(payload), "max_influences": 4, "rigid_bones_only": True,
                "checks": checks, "gameplay_verified": False, "performance_verified": False,
                "scope": "shared wind-rig pilot; no character replacement, blend tree, events or root motion"}
    (OUTPUT / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    (REPORT_FOLDER / "validation.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print("SKELETAL_PILOT_EXPORTED", json.dumps(manifest))


if __name__ == "__main__":
    main()
