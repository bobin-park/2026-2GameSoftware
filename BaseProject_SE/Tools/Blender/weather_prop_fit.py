"""Rest-space placement shared by runtime export and Blender fitting review."""
from mathutils import Vector


def fit(kind, name, p):
    if kind == 'ice-bag':
        return Vector((.46 + p.x * .38, .08 + p.y * .38, .40 + p.z * .38))
    # A back-carried umbrella leaves both hands and the tail attachment free.
    shaft = any(word in name.lower() for word in ['shaft', 'j grip', 'runner'])
    bend = max(0, min(1, (p.z - 1.0) / .48)) if shaft else 1
    return Vector((p.x, p.y + .65 * (1 - bend) + .10 * bend, 1.30 + p.z))


def wearable_object(kind, name):
    return not (kind == 'ice-bag' and 'review prop' in name.lower())
