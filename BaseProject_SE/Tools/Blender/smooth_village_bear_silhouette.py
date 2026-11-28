"""Refine the v31 bear's limb and torso contours while retaining the existing mesh."""
import math
from pathlib import Path

import bpy


ART = Path(__file__).resolve().parents[2] / "Art/Blender"
SOURCE = ART / "VillageBear_Bare_v31/VillageBear_Bare_v31.blend"
OUT = ART / "VillageBear_Bare_v32"
OUT.mkdir(exist_ok=True)
bpy.ops.wm.open_mainfile(filepath=str(SOURCE))
body = bpy.data.objects["Continuous bear body"]
world = body.matrix_world.copy()
local = world.inverted()


def smooth(start, end, value):
    t = max(0, min(1, (value - start) / (end - start)))
    return t * t * (3 - 2 * t)


def oval_correction(a, b, width, depth, weight, cap):
    distance = math.hypot(a, b)
    if distance < .01 or weight <= 0:
        return a, b
    radius = distance / math.hypot(a / width, b / depth)
    difference = max(-cap, min(cap, radius - distance))
    factor = 1 + difference * weight / distance
    return a * factor, b * factor


for vertex in body.data.vertices:
    point = world @ vertex.co
    x, y, z = point
    side = 1 if x >= 0 else -1
    reach = abs(x)
    if reach > .53 and 1.26 < z < 1.77:
        weight = .86 * smooth(.53, .69, reach) * (1 - smooth(1.04, 1.17, reach))
        weight *= smooth(1.26, 1.38, z)
        depth = .162 - .022 * smooth(.56, 1.11, reach)
        height = .171 - .018 * smooth(.60, 1.12, reach)
        ny, nz = oval_correction(y - .006, z - 1.521, depth, height, weight, .044)
        point.y, point.z = ny + .006, nz + 1.521
    elif .23 < z < .75 and y < .32:
        weight = .83 * smooth(.23, .36, z) * (1 - smooth(.61, .75, z))
        center = .292 - .029 * smooth(.34, .69, z)
        width = .220 + .014 * smooth(.32, .66, z)
        ny_center = .010 + .009 * smooth(.36, .61, z)
        nx, ny = oval_correction(reach - center, y - ny_center, width, .260, weight, .065)
        point.x, point.y = side * (center + nx), ny_center + ny
    if .76 < z < 1.47:
        waist = smooth(.78, 1.09, z)
        chest = smooth(1.13, 1.48, z)
        width = .54 + .076 * waist - .061 * chest
        depth = .364 + .052 * waist - .027 * chest
        weight = .72 * smooth(.76, .92, z) * (1 - smooth(1.34, 1.47, z))
        weight *= 1 - smooth(.35, .51, y)
        weight *= 1 - smooth(.39, .56, reach) * smooth(1.20, 1.35, z)
        point.x, centered_y = oval_correction(point.x, point.y - .014, width, depth, weight, .052)
        point.y = centered_y + .014
    vertex.co = local @ point

body.data.update()
scene = bpy.context.scene
bpy.context.preferences.filepaths.save_version = 0
scene.render.filepath = str(OUT / "VillageBear_preview.png")
bpy.ops.wm.save_as_mainfile(filepath=str(OUT / "VillageBear_Bare_v32.blend"))
bpy.ops.render.render(write_still=True)
print("BEAR_SILHOUETTE_READY", flush=True)
