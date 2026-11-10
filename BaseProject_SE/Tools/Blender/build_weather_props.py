"""Independent Blender review models: woodland umbrella and cloth ice pouch."""
import bpy
import math
import sys
from pathlib import Path
from mathutils import Vector
sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as r


def umbrella():
    r.start('Umbrella_v01')
    olive = r.material('Hand dyed olive waxed canvas', (.16, .22, .085), True, .65)
    sage = r.material('Alternating faded moss canvas', (.23, .29, .12), True, .68)
    piping = r.material('Weathered golden flax piping', (.36, .25, .11), True)
    bamboo = r.material('Oiled woodland umbrella ribs', (.19, .095, .033))
    radius = .67

    def surface(rad, a):
        scallop = 1 - .045 * math.cos(a * 8)
        return Vector((rad * scallop * math.cos(a), rad * scallop * math.sin(a),
                       1.48 - .34 * (rad / radius) ** 1.5 - .025 * math.cos(a * 8) * (rad / radius) ** 4))

    for panel in range(8):
        vertices, faces = [], []
        for row in range(13):
            rad = .018 + (radius - .018) * row / 12
            for j in range(13):
                a = (panel + j / 12) * math.tau / 8
                vertices.append(surface(rad, a))
        for row in range(12):
            for j in range(12):
                a = row * 13 + j
                faces.append((a, a + 13, a + 14, a + 1))
        obj = r.mesh('Sewn curved canopy panel ' + str(panel), vertices, faces, olive if panel % 2 else sage)
        thickness = obj.modifiers.new('Waxed fabric thickness', 'SOLIDIFY')
        thickness.thickness = .009
        angle = panel * math.tau / 8
        points = [surface(.02 + (radius - .02) * j / 20, angle) for j in range(21)]
        r.tube('Raised canopy seam', points, .007, piping, 7)
        r.tube('Curved bamboo supporting rib', [p - Vector((0, 0, .017)) for p in points], .011, bamboo, 8)
        r.tube('Scalloped stitched outer hem',
               [surface(radius, (panel + j / 24) * math.tau / 8) for j in range(25)], .012, piping, 8)
        edge = surface(radius, angle)
        r.ell('Rounded wooden rib tip', edge, (.023, .023, .025), bamboo)
        # Broken top stitches follow the curved surface, rather than floating above it.
        for j in range(12):
            rad = .12 + j * .039
            a = angle + .025
            r.tube('Canopy hand stitch', [surface(rad, a) + Vector((0, 0, .008)),
                   surface(rad + .015, a) + Vector((0, 0, .008))], .0023, r.palette['thread'], 5)
        r.tube('Underside folding support', [(0, 0, .91),
               surface(.36, angle) - Vector((0, 0, .025))], .008, bamboo, 8)
    r.tube('Straight wooden umbrella shaft', [(0, 0, .28), (0, 0, 1.51)], .022, bamboo, 12)
    # Rounded J handle, clearly visible beneath the open canopy.
    points = [(0, 0, .39), (0, 0, .25), (-.01, 0, .15), (-.055, 0, .09),
              (-.13, 0, .075), (-.19, 0, .11), (-.205, 0, .17)]
    r.tube('Carved wooden J grip', points, .039, r.palette['woodlight'], 16)
    r.ring('Shaft brass-free wooden runner', (0, 0, .91), (.042, .042), piping, .012)
    r.ell('Canopy centre carved cap', (0, 0, 1.49), (.055, .055, .035), bamboo)
    r.tube('Short top finial', [(0, 0, 1.48), (0, 0, 1.55)], [.022, .010], bamboo, 10)
    # Small repair panel gives the crafted item a lived-in appearance.
    patch = [surface(rad, a) + Vector((0, 0, .012))
             for rad, a in [(.31, -1.73), (.46, -1.73), (.46, -1.39), (.31, -1.39)]]
    r.mesh('Small hand repaired canopy patch', patch, [(0, 1, 2, 3)], sage)
    r.finish('Umbrella_v01', '생존용 우산', True)


def ice_cube(name, position, size, material, rotation):
    bpy.ops.mesh.primitive_cube_add(size=1, location=position, rotation=rotation)
    obj = bpy.context.object
    for col in list(obj.users_collection):
        col.objects.unlink(obj)
    r.model.objects.link(obj)
    obj.name = name
    obj.scale = size
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.data.materials.append(material)
    bevel = obj.modifiers.new('Soft melting ice corners', 'BEVEL')
    bevel.width = .027
    bevel.segments = 3
    obj.modifiers.new('Weighted ice face normals', 'WEIGHTED_NORMAL')


def ice_bag():
    r.start('IceBag_v01')
    cloth = r.material('Muted blue grey cooling linen', (.17, .27, .29), True)
    seam = r.material('Reinforced dark blue cloth', (.08, .15, .17), True)
    lining = r.material('Soft pale pouch lining', (.36, .45, .42), True)
    ice = r.material('Cloudy blue ice with worn edges', (.45, .69, .74), False, .22)
    bsdf = ice.node_tree.nodes['Principled BSDF']
    bsdf.inputs['Transmission Weight'].default_value = .38
    bsdf.inputs['IOR'].default_value = 1.31
    profile = [(.13, .025), (.25, .07), (.33, .22), (.35, .43), (.30, .65),
               (.20, .79), (.155, .85), (.19, .91)]
    vertices, faces = [], []
    sides = 64
    for radius, z in profile:
        for j in range(sides):
            a = j * math.tau / sides
            wrinkle = 1 + (.02 + .045 * z) * math.sin(a * 9 + z * 2)
            vertices.append((radius * math.cos(a) * wrinkle, radius * .78 * math.sin(a) * wrinkle, z))
    for row in range(len(profile) - 1):
        for j in range(sides):
            a = row * sides + j
            b = row * sides + (j + 1) % sides
            faces.append((a, b, b + sides, a + sides))
    faces.append(tuple(reversed(range(sides))))
    body = r.mesh('Rounded gathered cloth ice pouch', vertices, faces, cloth)
    body.data.materials.append(lining)
    thickness = body.modifiers.new('Lined insulating fabric', 'SOLIDIFY')
    thickness.thickness = .018
    thickness.material_offset = 1
    thickness.material_offset_rim = 1
    smoothing = body.modifiers.new('Soft linen folds', 'SUBSURF')
    smoothing.levels = 2
    r.ring('Rolled open pouch mouth', (0, 0, .90), (.19, .148), lining, .018)
    r.ring('Cinch cord around neck', (0, 0, .82), (.18, .14), r.palette['rope'], .014)
    for sign in [-1, 1]:
        r.tube('Loose knotted drawstring', [(sign * .05, -.15, .83),
               (sign * .11, -.25, .76), (sign * .09, -.28, .61)], .012, r.palette['rope'], 8)
        r.ell('Drawstring end knot', (sign * .09, -.28, .61), (.022, .021, .025), r.palette['rope'])
        for j in range(13):
            z = .12 + j * .041
            points = []
            for dz, da in [(0, 0), (.014, .025)]:
                height = z + dz
                for (ra, za), (rb, zb) in zip(profile, profile[1:]):
                    if za <= height <= zb:
                        radius = ra + (rb - ra) * (height - za) / (zb - za)
                        break
                angle = -math.pi / 2 + sign * (.70 + da)
                wrinkle = 1 + (.02 + .045 * height) * math.sin(angle * 9 + height * 2)
                points.append((radius * math.cos(angle) * wrinkle,
                               radius * .78 * math.sin(angle) * wrinkle - .005, height))
            r.tube('Visible hand stitched side seam', points, .003, r.palette['thread'], 5)
    r.ell('Reinforced cloth cooling patch', (0, -.267, .39), (.15, .019, .13), seam)
    # Embroidered snowflake denotes cooling without text.
    for j in range(3):
        a = j * math.pi / 3
        dx, dz = .077 * math.cos(a), .077 * math.sin(a)
        r.tube('Simple embroidered snow crystal', [(-dx, -.29, .39 - dz), (dx, -.29, .39 + dz)],
               .006, r.palette['thread'], 7)
    ice_cube('Ice visible through pouch mouth', (-.055, 0, .84), (.17, .15, .17), ice, (.1, .1, -.22))
    ice_cube('Second ice piece in mouth', (.075, .01, .87), (.14, .14, .16), ice, (.12, -.2, .32))
    ice_cube('Loose ice cube review prop', (.40, -.20, .10), (.19, .17, .18), ice, (.1, .14, .35))
    ice_cube('Small loose ice chip review prop', (.52, -.03, .065), (.13, .12, .12), ice, (.05, .2, -.2))
    r.finish('IceBag_v01', '얼음 주머니', True)


if __name__ == '__main__':
    args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    if not args or args[0] == 'umbrella':
        umbrella()
    if not args or args[0] == 'ice-bag':
        ice_bag()
