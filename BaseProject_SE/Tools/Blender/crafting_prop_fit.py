"""Shared bind-space fitting used by both game export and review renders."""
import math
from mathutils import Vector


def is_hood(obj):
    return any(s in obj.name for s in ['hood', 'ear opening']) and 'draw cord' not in obj.name


def fit(kind, p):
    if kind == 'bag-worn':
        return Vector((-p.x*.55, .52-p.y*.55, .66+p.z*.55))
    if kind == 'cover-body':
        result = Vector((p.x*.85, p.y*.95, .32+p.z*.98))
        # Lift the centre rear hem around the tail root, preserving side coverage.
        if p.y > .25 and result.z < .77:
            result.z += (.77-result.z)*math.exp(-(p.x/.15)**2)
        return result
    if kind == 'cover-hood':
        result = Vector((p.x*1.95, p.y*3.0-.10, 1.33+(p.z-.80)*1.18))
        # Keep the cloth outside the head/forelock envelope after fitting.
        centre = Vector((0, -.02, 1.665))
        radii = Vector((.60, .47, .60))
        local = result-centre
        distance = math.sqrt(sum((local[i]/radii[i])**2 for i in range(3)))
        if 0 < distance < 1:
            result = centre+local/distance
        return result
    return p.copy()
