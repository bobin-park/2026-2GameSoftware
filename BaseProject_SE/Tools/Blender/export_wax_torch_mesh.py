"""Build the beeswax torch mesh in the game's upright, ground-origin coordinates."""

import math
from pathlib import Path
import struct

from mathutils import Vector


OUT = Path(__file__).resolve().parents[2] / "SimpleGame/Assets/Models/Torch_v1/wax-torch.sgmesh"
SIDES = 32
vertices = []


def lathe(profile, palette, variation=0.0, wobble=0.0):
    rings = []
    for radius, height in profile:
        ring = []
        for index in range(SIDES):
            angle = math.tau * index / SIDES
            edge = radius * (1 + variation * (math.sin(5 * angle) + .4 * math.sin(11 * angle)))
            ring.append(Vector((edge * math.cos(angle),
                                height + wobble * radius * math.sin(3 * angle),
                                edge * math.sin(angle))))
        rings.append(ring)

    for band, (lower, upper) in enumerate(zip(rings, rings[1:])):
        for index in range(SIDES):
            side = (index + 1) % SIDES
            shade = 1.0 + .055 * math.sin(index * 2.4) + .025 * math.cos(index * .8 + band)
            color = tuple(min(1.0, channel * shade) for channel in palette[band])
            for a, b, c in ((lower[index], upper[index], upper[side]),
                            (lower[index], upper[side], lower[side])):
                normal = (b - a).cross(c - a)
                if normal.length_squared > 1e-14:
                    normal.normalize()
                    vertices.extend((*point, *normal, *color, 0.0) for point in (a, b, c))


def main():
    wood = (.41, .23, .12)
    cut = (.68, .42, .21)
    linen = (.46, .32, .20)
    hemp = (.68, .49, .29)
    wax = (.96, .76, .39)
    honey = (.78, .48, .18)
    pale = (1.0, .88, .58)
    char = (.22, .13, .08)

    lathe([(0, 0), (.040, 0), (.053, .028), (.051, .21), (.047, .45),
           (.055, .71), (.047, .84), (0, .84)], [cut, wood, wood, wood, wood, wood, cut], .09)
    lathe([(.049, .16), (.061, .173), (.060, .363), (.049, .376)],
          [hemp, linen, hemp], .03)
    for i in range(6):
        y = .177 + i * .037
        lathe([(.056, y), (.064, y + .006), (.064, y + .012), (.056, y + .018)],
              [linen, hemp, linen], .025, .09)

    lathe([(0, .64), (.069, .64), (.105, .688), (.112, .735), (.145, .808),
           (.151, .909), (.135, .966), (.095, .983), (.055, .963), (0, .955)],
          [honey, honey, wax, wax, wax, pale, pale, wax, honey], .075, .12)
    for i in range(3):
        y = .668 + i * .017
        lathe([(.078, y), (.105, y + .006), (.107, y + .011), (.087, y + .016)],
              [linen, hemp, linen], .035, .065)
    lathe([(0, .944), (.037, .944), (.034, .988), (.024, 1.025), (0, 1.032)],
          [char, char, (.32, .20, .10), char], .12)

    payload = b"".join(struct.pack("<10f", *vertex) for vertex in vertices)
    checksum = 14695981039346656037
    for byte in payload:
        checksum = ((checksum ^ byte) * 1099511628211) & 0xFFFFFFFFFFFFFFFF
    OUT.write_bytes(struct.pack("<8sIIIIQ", b"SGMESH1\0", 1, 40, len(vertices), len(payload), checksum) + payload)
    print(f"WAX_TORCH_MESH_OK {len(vertices) // 3} triangles")


if __name__ == "__main__":
    main()
