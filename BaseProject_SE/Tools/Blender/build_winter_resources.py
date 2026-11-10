"""Native Blender winter pelt and coat visual-review sources; no runtime export."""
import math
import random
import sys
from pathlib import Path
from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as r

random.seed(210)


def tuft(name, position, direction, length, width, material):
    p = Vector(position)
    d = Vector(direction).normalized()
    r.tube(name, [p, p + d * length * .55 + Vector((0, 0, .009)), p + d * length],
           [width, width * .75, .0015], material, 7)


def pelt():
    r.start('WinterFur_v01')
    dark = r.material('Chestnut guard hairs', (.065, .020, .007))
    medium = r.material('Warm brown underfur', (.135, .048, .014))
    light = r.material('Soft amber fur tips', (.22, .09, .026))
    suede = r.material('Warm tan hide underside', (.46, .30, .15), True)
    # Rounded folded hide with a visible, lighter underside between layers.
    for row, (z, sx, sy) in enumerate([(.07, .57, .40), (.115, .57, .40), (.17, .55, .38)]):
        r.ell('Rounded folded hide layer ' + str(row), (0, 0, z), (sx, sy, .065),
              suede if row == 1 else medium)
    for i in range(1200):
        a = random.uniform(0, math.tau)
        radius = math.sqrt(random.random())
        x, y = .54 * radius * math.cos(a), .37 * radius * math.sin(a)
        z = .17 + .065 * math.sqrt(max(0, 1 - radius * radius))
        tuft('Layered fur lock', (x, y, z), (x * .5, -.65, .16),
             random.uniform(.045, .085), random.uniform(.002, .004),
             random.choice([dark, medium, medium, light]))
    for i in range(260):
        a = i * math.tau / 260
        x, y = .56 * math.cos(a), .40 * math.sin(a)
        tuft('Irregular soft pelt fringe', (x, y, .15 + .020 * math.sin(a * 7)),
             (math.cos(a), math.sin(a), -.2), random.uniform(.045, .085), .005,
             random.choice([dark, medium, light]))
    # A loose narrow leather tie makes the resource read as a stored material.
    r.tube('Soft leather binding', [(-.13, -.39, .14), (-.13, -.32, .21),
           (-.13, 0, .25), (-.13, .31, .21)], .022, r.palette['trim'], 10)
    r.ell('Leather binding knot', (-.13, -.39, .15), (.045, .025, .035), suede)
    r.finish('WinterFur_v01', '겨울털', True)


def coat():
    r.start('WinterCoat_v01')
    cloth = r.material('Weathered chestnut woven shell', (.26, .135, .061), True)
    leather = r.material('Dark leather reinforcement', (.12, .054, .022), True)
    lining = r.material('Warm oatmeal shearling', (.62, .47, .28))
    tips = r.material('Light shearling tips', (.73, .59, .39))
    # Continuous open-front garment shell: neckline, shoulders, chest and flared hem.
    profile = [(.40, .34, .24), (.44, .37, .25), (.65, .34, .25),
               (.90, .37, .27), (1.09, .43, .25), (1.18, .33, .21), (1.27, .20, .17)]
    vertices, faces = [], []
    steps = 64
    for z, rx, ry in profile:
        for j in range(steps + 1):
            a = .16 + j / steps * (math.tau - .32)
            wrinkle = .009 * math.sin(a * 7 + z * 11)
            vertices.append(((rx + wrinkle) * math.sin(a), -(ry + wrinkle) * math.cos(a), z))
    for row in range(len(profile) - 1):
        for j in range(steps):
            a = row * (steps + 1) + j
            faces.append((a, a + 1, a + steps + 2, a + steps + 1))
    shell = r.mesh('Continuous open-front winter coat', vertices, faces, cloth)
    shell.data.materials.append(lining)
    solid = shell.modifiers.new('Lined fabric thickness', 'SOLIDIFY')
    solid.thickness = .035
    solid.material_offset = 1
    solid.material_offset_rim = 1
    sub = shell.modifiers.new('Soft cloth silhouette', 'SUBSURF')
    sub.levels = 2
    # Front plackets and matching hand stitches.
    for sign in [-1, 1]:
        r.ell('Soft tailored shoulder bridge', (sign * .365, 0, 1.075),
              (.19, .225, .155), cloth)
        points = [(sign * rx * math.sin(.16), -ry * math.cos(.16) - .014, z)
                  for z, rx, ry in profile]
        r.tube('Leather front opening', points, .021, leather, 10)
        for k in range(24):
            z = .46 + k * .028
            rx = .35 if z < 1.1 else .28
            x = sign * (rx * math.sin(.16) + .028)
            r.tube('Hand sewn front stitch', [(x, -.267, z), (x, -.267, z + .012)],
                   .0028, r.palette['thread'], 5)
        # Hollow sleeves follow a relaxed downward arm angle.
        centers = [Vector((sign * .35, 0, 1.07)), Vector((sign * .51, -.005, 1.0)),
                   Vector((sign * .66, -.02, .84)), Vector((sign * .77, -.045, .68))]
        radii = [.18, .18, .155, .145]
        normal = Vector((0, 1, 0))
        axis = (centers[-1] - centers[0]).normalized()
        other = axis.cross(normal).normalized()
        sv, sf = [], []
        for center, radius in zip(centers, radii):
            for j in range(32):
                a = j * math.tau / 32
                sv.append(center + radius * (normal * math.cos(a) + other * math.sin(a)))
        for row in range(3):
            for j in range(32):
                a = row * 32 + j
                b = row * 32 + (j + 1) % 32
                sf.append((a, b, b + 32, a + 32))
        sleeve = r.mesh('Hollow relaxed sleeve', sv, sf, cloth)
        sleeve.data.materials.append(lining)
        thickness = sleeve.modifiers.new('Shearling sleeve lining', 'SOLIDIFY')
        thickness.thickness = .035
        thickness.material_offset = 1
        smoothing = sleeve.modifiers.new('Soft sleeve folds', 'SUBSURF')
        smoothing.levels = 2
        ring = [centers[-1] + .145 * (normal * math.cos(j * math.tau / 48) +
                other * math.sin(j * math.tau / 48)) for j in range(49)]
        r.tube('Thick fur lined cuff', ring, .040, lining, 10)
        for j in range(32):
            a = j * math.tau / 32
            point = centers[-1] + .158 * (normal * math.cos(a) + other * math.sin(a))
            tuft('Cuff fleece curl', point, (0, -.2, .5), .035, .012,
                 lining if j % 3 else tips)
        # Subtle reinforced pocket with flap and stitching.
        pocket = r.ell('Reinforced rounded pocket', (sign * .235, -.218, .65), (.10, .028, .115), leather)
        pocket.rotation_euler.z = sign * -.22
        r.tube('Pocket welt', [(sign * .15, -.25, .73), (sign * .30, -.24, .72)],
               .012, cloth, 8)
    r.ring('Deep shearling neck collar', (0, 0, 1.255), (.235, .19), lining, .065)
    for j in range(75):
        a = j * math.tau / 75
        point = (.255 * math.cos(a), .205 * math.sin(a), 1.28)
        tuft('Soft collar fleece', point, (math.cos(a), math.sin(a), .4), .035, .015,
             lining if j % 3 else tips)
    hem = [(v[0], v[1], .415) for v in vertices[:steps + 1]]
    r.tube('Warm shearling lower hem', hem, .038, lining, 10)
    for z in [.66, .86, 1.06]:
        r.tube('Braided toggle loop', [(-.075, -.283, z), (0, -.305, z - .015),
               (.075, -.283, z)], .009, r.palette['rope'], 8)
        toggle = r.ell('Carved wooden toggle', (.055, -.306, z), (.052, .014, .012), r.palette['woodlight'])
        toggle.rotation_euler.y = -.18
    # Short back vent gives the future tail fitting a clear adjustment boundary.
    r.tube('Back tailoring seam', [(0, .26, .53), (0, .27, .8), (0, .23, 1.1)],
           .006, leather, 7)
    r.finish('WinterCoat_v01', '방한 외투', True)


if __name__ == '__main__':
    args = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
    if not args or args[0] == 'fur':
        pelt()
    if not args or args[0] == 'coat':
        coat()
