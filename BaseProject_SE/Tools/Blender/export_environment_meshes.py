"""Export bounded, normalized v1 environment meshes using Blender's bundled Python.

Does not save or overwrite any .blend source. Runtime v1 carries position/normal/display RGB/sway,
not UVs, textures, bones or Blender shader graphs. Those remain in the authoring source.
"""

import argparse
import json
import math
from pathlib import Path
import struct
import sys

import bpy
from mathutils import Vector


ROOT = Path(__file__).resolve().parents[2]
SOURCE = ROOT / "Art/Blender/StylePilot_v02/Forest_Tone_Pilots_v02.blend"
OUTPUT = ROOT / "SimpleGame/Assets/Models/Environment_v1"
MAGIC = b"SGMESH1\0"
VERSION, STRIDE, MAX_VERTICES = 1, 40, 90000
ASSETS = (
    {"collection": "Pilot_v02_Broadleaf", "file": "broadleaf.sgmesh", "triangles": 6000,
     "height": 1.02, "width": 1.10, "center_footprint": False},
    {"collection": "Pilot_v02_MossRock", "file": "moss_rock.sgmesh", "triangles": 3000,
     "height": .60, "width": .80, "center_footprint": True},
)


def checksum(payload):
    value = 14695981039346656037
    for byte in payload:
        value = ((value ^ byte) * 1099511628211) & 0xffffffffffffffff
    return value


def display_rgb(value):
    value = max(0.0, min(1.0, value))
    return 12.92 * value if value <= .0031308 else 1.055 * value ** (1 / 2.4) - .055


def export_asset(spec, scratch, textured=False, skin=None, write_mesh=True):
    source = bpy.data.collections.get(spec["collection"])
    if source is None:
        raise RuntimeError("Missing source collection: " + spec["collection"])
    originals = sorted((obj for obj in source.objects if obj.type == "MESH"), key=lambda obj: obj.name)
    if not originals:
        raise RuntimeError("No source meshes")
    source_triangles = 0
    objects = []
    for obj in originals:
        obj.data.calc_loop_triangles()
        source_triangles += len(obj.data.loop_triangles)
        copy = obj.copy()
        copy.data = obj.data.copy()
        scratch.objects.link(copy)
        copy.hide_viewport = copy.hide_render = False
        for modifier in list(copy.modifiers):
            if modifier.type == "ARMATURE":
                copy.modifiers.remove(modifier)  # Bind/rest geometry; no double wind deformation.
        decimate = copy.modifiers.new("Runtime export reduction", "DECIMATE")
        decimate.use_collapse_triangulate = True
        if spec.get("triangulate_ngons", False):
            copy.modifiers.new("Runtime tangent triangulation", "TRIANGULATE")
        objects.append((copy, decimate))

    ratio = min(1.0, spec["triangles"] / source_triangles)
    records = []
    try:
        for attempt in range(5):
            records = []
            tangent_repairs = 0
            for obj, modifier in objects:
                modifier.ratio = ratio
            bpy.context.view_layer.update()
            depsgraph = bpy.context.evaluated_depsgraph_get()
            for obj, _ in objects:
                evaluated = obj.evaluated_get(depsgraph)
                mesh = evaluated.to_mesh(preserve_all_data_layers=True, depsgraph=depsgraph)
                try:
                    mesh.calc_loop_triangles()
                    if textured:
                        if mesh.uv_layers.active is None:
                            raise RuntimeError("Missing evaluated UVs: " + obj.name)
                        mesh.calc_tangents(uvmap=mesh.uv_layers.active.name)
                    color = mesh.color_attributes.get("Color")
                    sway = mesh.attributes.get("sway_weight")
                    if color is None or color.domain not in {"CORNER", "POINT"}:
                        raise RuntimeError("Missing evaluated Color: " + obj.name)
                    if sway is None or sway.domain != "POINT":
                        raise RuntimeError("Missing evaluated sway_weight: " + obj.name)
                    matrix = evaluated.matrix_world
                    normal_matrix = matrix.to_3x3().inverted().transposed()
                    mirrored = matrix.to_3x3().determinant() < 0
                    for triangle in mesh.loop_triangles:
                        layer = -1
                        if textured:
                            mat = mesh.materials[triangle.material_index]
                            kinds = {kind for kind in ("Bark", "Leaf", "Stone", "Moss")
                                     if any(node.type == "TEX_IMAGE" and node.image and
                                            node.image.name.startswith(kind + "_")
                                            for node in mat.node_tree.nodes)}
                            if len(kinds) != 1:
                                raise RuntimeError("Unknown runtime material: " + mat.name)
                            layer = ("Bark", "Leaf", "Stone", "Moss").index(kinds.pop())
                        loops = list(triangle.loops)
                        if mirrored:
                            loops.reverse()
                        vertices = []
                        for loop in loops:
                            vertex = mesh.loops[loop].vertex_index
                            position = matrix @ mesh.vertices[vertex].co
                            normal = (normal_matrix @ mesh.corner_normals[loop].vector).normalized()
                            rgba = color.data[loop if color.domain == "CORNER" else vertex].color
                            weight = sway.data[vertex].value
                            extra = ()
                            if textured:
                                tangent = matrix.to_3x3() @ mesh.loops[loop].tangent
                                tangent = tangent - normal * tangent.dot(normal)
                                if tangent.length_squared < 1e-12:
                                    # A collapsed UV on an end cap has no unique tangent. Use a
                                    # deterministic orthogonal basis, not a zero vector/NaN in GPU normals.
                                    axis = Vector((0, 1, 0)) if abs(normal.y) < .9 else Vector((1, 0, 0))
                                    tangent = axis.cross(normal)
                                    tangent_repairs += 1
                                tangent.normalize()
                                sign = mesh.loops[loop].bitangent_sign * (-1 if mirrored else 1)
                                if sign == 0:
                                    sign = 1
                                uv = mesh.uv_layers.active.data[loop].uv
                                extra = (uv.x, uv.y, tangent.x, tangent.z, -tangent.y, sign, layer)
                            influence = None
                            if skin is not None:
                                groups = [(skin["bones"][obj.vertex_groups[g.group].name], g.weight)
                                          for g in mesh.vertices[vertex].groups if g.weight > 1e-7]
                                groups.sort(key=lambda pair: (-pair[1], pair[0]))
                                if not groups or sum(w for _, w in groups[4:]) > .001:
                                    raise RuntimeError("Invalid or excessive skin influences: " + obj.name)
                                groups = groups[:4]
                                total = sum(w for _, w in groups)
                                influence = ([i for i, _ in groups] + [0] * (4 - len(groups)),
                                             [w / total for _, w in groups] + [0.] * (4 - len(groups)))
                            vertices.append((position, normal, tuple(display_rgb(c) for c in rgba[:3]),
                                             weight, extra, influence))
                        records.append(vertices)
                finally:
                    evaluated.to_mesh_clear()
            if len(records) <= spec["triangles"]:
                break
            ratio *= .95 * spec["triangles"] / len(records)
        if len(records) > spec["triangles"] or not records:
            raise RuntimeError("Unable to meet export triangle budget")

        points = [v[0] for triangle in records for v in triangle]
        minimum = Vector(tuple(min(p[axis] for p in points) for axis in range(3)))
        maximum = Vector(tuple(max(p[axis] for p in points) for axis in range(3)))
        extent = maximum - minimum
        scale = min(spec["height"] / extent.z, spec["width"] / max(extent.x, extent.y))
        center = (minimum + maximum) * .5 if spec["center_footprint"] else Vector((0, 0, 0))
        pivot = Vector((center.x, center.y, minimum.z))
        output = []
        skin_rows = []
        dropped = 0
        for triangle in records:
            data = []
            for position, normal, rgb, weight, extra, influence in triangle:
                p = (position - pivot) * scale
                n = Vector((normal.x, normal.z, -normal.y)).normalized()
                row = (p.x, p.z, -p.y, n.x, n.y, n.z, *rgb, max(0.0, min(1.0, weight)), *extra)
                if not all(math.isfinite(v) for v in row) or max(abs(v) for v in row[:3]) > 2:
                    raise RuntimeError("Nonfinite or oversized export geometry")
                data.append(row)
            a, b, c = (Vector(row[:3]) for row in data)
            if (b - a).cross(c - a).length_squared <= 1e-16:
                dropped += 1
                continue
            output.extend(data)
            if skin is not None:
                skin_rows.extend(vertex[5] for vertex in triangle)
        if not output or len(output) > MAX_VERTICES:
            raise RuntimeError("Export vertex limit exceeded")
        version, stride, fields = (2, 68, "<17f") if textured else (VERSION, STRIDE, "<10f")
        payload = b"".join(struct.pack(fields, *row) for row in output)
        header = struct.pack("<8sIIIIQ", MAGIC, version, stride, len(output), len(payload), checksum(payload))
        path = OUTPUT / spec["file"]
        if write_mesh:
            path.write_bytes(header + payload)
        if skin is not None:
            skin["influences"] = skin_rows
            skin["mesh_rows"] = output
            skin["checksum"] = checksum(payload)
        return {
            "collection": spec["collection"], "file": spec["file"],
            "source_triangles": source_triangles, "triangle_budget": spec["triangles"],
            "triangles": len(output) // 3, "vertices": len(output), "bytes": len(header) + len(payload),
            "reduction_ratio": ratio, "degenerate_triangles_skipped": dropped,
            "scale_from_source": scale, "pivot_blender": list(pivot),
            "minimum": [min(row[i] for row in output) for i in range(3)],
            "maximum": [max(row[i] for row in output) for i in range(3)],
            "sway_min": min(row[9] for row in output), "sway_max": max(row[9] for row in output),
            "material_layers": sorted({int(row[16]) for row in output}) if textured else [],
            "degenerate_uv_tangent_repairs": tangent_repairs,
        }
    finally:
        for obj, _ in objects:
            mesh = obj.data
            bpy.data.objects.remove(obj, do_unlink=True)
            bpy.data.meshes.remove(mesh)


def main():
    global OUTPUT, SOURCE
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", type=Path, default=SOURCE)
    parser.add_argument("--output", type=Path, default=OUTPUT)
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else [])
    SOURCE, OUTPUT = args.source.resolve(), args.output.resolve()
    if not SOURCE.is_file() or OUTPUT == SOURCE.parent:
        raise RuntimeError("Invalid source or output location")
    OUTPUT.mkdir(parents=True, exist_ok=True)
    bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
    bpy.context.scene.frame_set(1)
    scratch = bpy.data.collections.new("Runtime_Export_Temporary_NOT_SAVED")
    bpy.context.scene.collection.children.link(scratch)
    assets = [export_asset(spec, scratch) for spec in ASSETS]
    manifest = {
        "format": "SGMESH1", "version": VERSION, "stride_bytes": STRIDE,
        "attributes": ["position_xyz", "normal_xyz", "display_rgb", "sway_weight"],
        "coordinate_transform": "Blender (x,y,z) -> game (x,z,-y)",
        "color": "linear Blender Color converted to display sRGB; existing engine gamma approximation retained",
        "source": SOURCE.relative_to(ROOT).as_posix() if SOURCE.is_relative_to(ROOT) else SOURCE.name,
        "source_saved": False, "blender": bpy.app.version_string,
        "target": {"width": 1920, "height": 1080, "fps_goal": 60, "performance_verified": False},
        "runtime_animation": "shader sway only; source skeleton/skin/clip and texture maps are not in v1",
        "assets": assets,
    }
    (OUTPUT / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    print("ENVIRONMENT_MESH_EXPORTED", json.dumps(manifest))


if __name__ == "__main__":
    main()
