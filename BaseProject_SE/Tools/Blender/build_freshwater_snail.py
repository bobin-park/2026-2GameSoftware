"""Build the freshwater snail review model with a tapered, spiralling shell."""
import math
import sys
from pathlib import Path

from mathutils import Vector

sys.path.insert(0, str(Path(__file__).resolve().parent))
import craft_prop_common as props

props.start("FreshwaterSnail_v01")
shell = props.material("Olive brown shell", (.19, .135, .061), roughness=.40)
seam = props.material("Dark shell sutures", (.092, .066, .034), roughness=.48)
lip = props.material("Worn amber shell lip", (.31, .211, .095), roughness=.46)
skin = props.material("Slate olive foot", (.14, .168, .093), roughness=.57)
dark = props.material("Dark eye spots", (.026, .025, .016))

vertices = []
rows, sides = 90, 40
for row in range(rows + 1):
    t = row / rows
    envelope = (.31 + .52 * t) * (1 - t) ** .79 + .015
    for side in range(sides):
        angle = side * math.tau / sides
        phase = (5 * t - angle / math.tau) % 1
        groove = math.exp(-((min(phase, 1 - phase)) / .10) ** 2)
        radius = envelope * (1 - .20 * groove + .018 * math.sin(22 * angle + 13 * t))
        vertices.append((-.12 + 1.33 * t, radius * math.cos(angle),
                         .40 + .26 * t + radius * math.sin(angle)))
faces = []
for row in range(rows):
    for side in range(sides):
        a = row * sides + side
        b = row * sides + (side + 1) % sides
        faces.append((a, b, b + sides, a + sides))
faces.append(tuple(rows * sides + side for side in reversed(range(sides))))
obj = props.mesh("Tapered five-whorl shell", vertices, faces, shell)
obj.data.materials.append(seam)
for face in list(obj.data.polygons)[:-1]:
    row, side = divmod(face.index, sides)
    phase = (5 * (row + .5) / rows - (side + .5) / sides) % 1
    face.material_index = int(min(phase, 1 - phase) < .075)

props.ring("Oval shell opening", (-.126, 0, .395), (.307, .295), lip, .023, "YZ")
props.ell("Shaded aperture", (-.122, 0, .395), (.056, .274, .265), seam)
props.ell("Low crawling foot", (.11, 0, .10), (.76, .241, .115), skin)
props.ell("Head emerging from aperture", (-.44, 0, .179), (.31, .18, .116), skin)
for sign in (-1, 1):
    tip = (-.80, sign * .208, .292)
    props.tube("Short sensory tentacle", [(-.54, sign * .104, .21),
                                         (-.69, sign * .161, .255), tip],
               [.027, .019, .008], skin, 8)
    props.ell("Eye at tentacle base", (-.62, sign * .137, .236), (.024, .016, .019), dark)

props.finish("FreshwaterSnail_v01", "다슬기")
