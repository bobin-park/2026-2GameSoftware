"""Shared rest-space fit for export and Blender review."""
import math
from mathutils import Vector


def fit(p, sleeve=False):
    z = p.z + .32
    blend = max(0, min(1, (z - 1.0) / .25))
    sx = .92 if sleeve else 1.28 * (1 - blend) + .92 * blend
    sy = 1.10 if sleeve else 1.65 * (1 - blend) + 1.10 * blend
    result = Vector((p.x * sx, p.y * sy, z))
    if p.y > .12 and result.z < .65:
        result.z += (.65 - result.z) * math.exp(-(p.x / .16) ** 2)
    return result
