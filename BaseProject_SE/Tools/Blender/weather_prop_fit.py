"""Rest-space placement shared by runtime export and Blender fitting review."""
from mathutils import Vector


def fit(kind, name, p):
    if kind == 'ice-bag':
        return Vector((.46 + p.x * .38, .08 + p.y * .38, .40 + p.z * .38))
    return Vector((p.x, p.y + .10, 1.30 + p.z))


def wearable_object(kind, name):
    if kind == 'umbrella':
        return not any(word in name.lower() for word in ['shaft', 'j grip', 'runner', 'folding support'])
    return not (kind == 'ice-bag' and 'review prop' in name.lower())
