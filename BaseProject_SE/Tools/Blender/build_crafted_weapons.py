"""Build the three stylized weapon meshes in game scale. Run with Blender -b -P."""

import math
from pathlib import Path
import struct
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
from export_environment_meshes import checksum


OUTPUT = Path(__file__).resolve().parents[2] / "SimpleGame/Assets/Models/Tools_v1"


def tube(points, radii, shade, sides=16):
    """Sweep elliptical rings through the path, keeping the broad axis horizontal."""
    vertices = []
    faces = []
    for index, point in enumerate(points):
        tangent = (points[min(index + 1, len(points) - 1)] - points[max(index - 1, 0)]).normalized()
        reference = Vector((0, 0, 1)) if abs(tangent.z) < .95 else Vector((1, 0, 0))
        right = reference.cross(tangent).normalized()
        up = tangent.cross(right).normalized()
        for side in range(sides):
            angle = math.tau * side / sides
            x, y = radii[index]
            vertices.append(point + right * (math.cos(angle) * x) + up * (math.sin(angle) * y))
            if index + 1 < len(points):
                a = index * sides + side
                b = index * sides + (side + 1) % sides
                faces.append((a, b, b + sides, a + sides))
    faces += [tuple(reversed(range(sides))), tuple(range(len(vertices) - sides, len(vertices)))]
    return vertices, faces, shade


def smooth_path(function, radius, shade, sections=24, sides=16):
    samples = [step / sections for step in range(sections + 1)]
    return tube([Vector(function(t)) for t in samples], [radius(t) for t in samples], shade, sides)


def constant(rgb):
    return lambda _face: rgb


def lacquer(face):
    grain = .032 * math.sin(face.center.y * 73 + face.center.x * 19)
    return (.60 + grain, .145 + grain * .5, .094 + grain * .38)


def brass(face):
    edge = .047 * math.cos(face.center.y * 114)
    return (.85 + edge, .62 + edge, .24 + edge * .5)


def cane(face):
    grain = .062 * math.sin(face.center.x * 81 + face.center.y * 37)
    ridge = .07 * abs(face.normal.z)
    return (.90 + grain * .4 + ridge, .64 + grain + ridge, .103 + grain * .45)


def banana_boomerang():
    parts = [smooth_path(
        lambda t: (1.50 * (t - .5), .51 * abs(2 * t - 1) ** 1.62 - .14, .12 + .05 * abs(2 * t - 1)),
        lambda t: (.022 + .16 * math.sin(math.pi * t) ** .68,
                   .018 + .075 * math.sin(math.pi * t) ** .78),
        cane, 42, 20)]
    # Two contrasting rows of bindings mark the balanced grip.
    for shift in (-.09, .065):
        parts.append(smooth_path(
            lambda t: (shift + .055 * (t - .5), -.14 + .174 * math.cos(math.tau * 2 * t),
                       .125 + .096 * math.sin(math.tau * 2 * t)),
            lambda _t: (.014, .014), constant((.76, .53, .26)), 36, 9))
    for sign in (-1, 1):
        parts.append(smooth_path(
            lambda t: (sign * (.57 + .177 * t), .51 * ((.57 + .177 * t) / .75) ** 1.62 - .14, .17),
            lambda t: (.052 * (1 - t) + .015, .038 * (1 - t) + .012),
            constant((.37, .235, .085)), 8, 14))
    return parts


def staff():
    parts = [smooth_path(lambda t: (0, .70 - 1.98 * t, .105),
                         lambda t: (.063 + .012 * (1 - math.sin(math.pi * t)),) * 2,
                         lacquer, 32, 20)]
    for end, sign in ((.70, -1), (-1.28, 1)):
        offsets = (0, .018, .055, .11, .15, .17)
        profile = (.043, .078, .091, .091, .082, .062)
        parts.append(tube([Vector((0, end + sign * t, .105)) for t in offsets],
                          [(r, r) for r in profile], brass, 24))
        for offset in (.05, .125):
            parts.append(tube([Vector((0, end + sign * (offset + t), .105))
                               for t in (0, .006, .015, .02)],
                              [(r, r) for r in (.087, .099, .099, .086)], brass, 24))
    parts.append(smooth_path(lambda t: (0, -.06 - .36 * t, .105),
                             lambda _t: (.069, .069), constant((.25, .127, .069)), 6))
    parts.append(smooth_path(
        lambda t: (.073 * math.cos(math.tau * 10 * t), -.06 - .36 * t,
                   .105 + .073 * math.sin(math.tau * 10 * t)),
        lambda _t: (.014, .014), constant((.59, .36, .20)), 150, 8))
    return parts


def coconut_shell():
    rings, sides = 24, 40
    vertices = [Vector((0, 0, .023))]
    faces = []
    for ring in range(1, rings):
        angle = math.pi * ring / rings
        for side in range(sides):
            azimuth = math.tau * side / sides
            lobes = 1 + .058 * math.cos(3 * azimuth + .27 * math.cos(angle))
            fibers = 1 + .019 * math.cos(17 * azimuth + 2 * angle) + .012 * math.sin(23 * azimuth)
            radius = .36 * math.sin(angle) * lobes * fibers
            vertices.append(Vector((radius * math.cos(azimuth), radius * .94 * math.sin(azimuth),
                                    .347 - .324 * math.cos(angle))))
            index = 1 + (ring - 1) * sides + side
            following = 1 + (ring - 1) * sides + (side + 1) % sides
            if ring == 1:
                faces.append((0, following, index))
            if ring + 1 < rings:
                faces.append((index, following, following + sides, index + sides))
    vertices.append(Vector((0, 0, .671)))
    for side in range(sides):
        first = 1 + (rings - 2) * sides
        faces.append((first + side, first + (side + 1) % sides, len(vertices) - 1))

    def shell_color(face):
        x, y, z = face.center
        angle = math.atan2(y, x)
        ridges = .05 * math.sin(17 * angle + z * 5) + .036 * math.sin(23 * angle - z * 5)
        mottling = .035 * math.sin(27 * x + 15 * y + 19 * z)
        return (.52 + ridges + mottling, .312 + ridges * .7 + mottling, .16 + ridges * .5 + mottling * .6)

    return vertices, faces, shell_color


def coconut_bomb():
    parts = [coconut_shell()]
    parts.append(smooth_path(lambda t: (0, 0, .635 + .105 * t),
                             lambda t: (.12 - .04 * t,) * 2, brass, 10, 20))
    parts.append(smooth_path(
        lambda t: (.111 * math.cos(math.tau * 3 * t), .111 * math.sin(math.tau * 3 * t), .645 + .07 * t),
        lambda _t: (.015, .015), constant((.75, .56, .30)), 70, 9))
    parts.append(smooth_path(lambda t: (.155 * t * t, -.06 * t, .725 + .145 * math.sin(t * 2)),
                             lambda t: (.031 - .012 * t,) * 2, constant((.35, .215, .105)), 18))
    parts.append(smooth_path(lambda t: (.137 + .028 * t, -.057 - .01 * t, .858 - .003 * t),
                             lambda t: (.022 - .008 * t,) * 2, constant((.97, .46, .12)), 5, 12))
    return parts


def export(name, parts):
    payload = bytearray()
    count = 0
    for index, (vertices, faces, shade) in enumerate(parts):
        mesh = bpy.data.meshes.new(f"{name}-{index}")
        mesh.from_pydata(vertices, [], faces)
        mesh.update()
        for face in mesh.polygons:
            face.use_smooth = len(face.vertices) <= 4
        mesh.calc_loop_triangles()
        for tri in mesh.loop_triangles:
            if tri.area <= 1e-9:
                continue
            color = tuple(max(0, min(1, channel)) for channel in shade(mesh.polygons[tri.polygon_index]))
            for loop in tri.loops:
                x, y, z = mesh.vertices[mesh.loops[loop].vertex_index].co
                nx, ny, nz = mesh.corner_normals[loop].vector
                payload.extend(struct.pack("<10f", x, z, -y, nx, nz, -ny, *color, 0))
                count += 1
        bpy.data.meshes.remove(mesh)
    header = struct.pack("<8sIIIIQ", b"SGMESH1\0", 1, 40, count, len(payload), checksum(payload))
    (OUTPUT / (name + ".sgmesh")).write_bytes(header + payload)
    print(f"{name}: {count // 3} triangles", flush=True)


if __name__ == "__main__":
    for name, builder in (("banana-boomerang", banana_boomerang), ("staff", staff), ("coconut-bomb", coconut_bomb)):
        export(name, builder())
