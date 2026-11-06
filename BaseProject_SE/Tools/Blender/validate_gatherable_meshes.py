"""Check delivered SGMESH1 data against EnvironmentMesh::Read invariants, including triangle area."""
import hashlib
import json
import math
import struct
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FOLDER = ROOT / 'SimpleGame/Assets/Models/Gatherables_v1'


def f32(value):
    return struct.unpack('<f', struct.pack('<f', value))[0]


def validate(path):
    data = path.read_bytes()
    assert len(data) >= 32, 'truncated_header'
    magic, version, stride, count, size, expected = struct.unpack('<8sIIIIQ', data[:32])
    assert magic == b'SGMESH1\0' and version == 1 and stride == 40, 'unsupported_format'
    assert 0 < count <= 90000 and count % 3 == 0, 'invalid_vertex_count'
    assert len(data) == size + 32 and size == count * stride, 'invalid_file_length'
    value = 14695981039346656037
    for byte in data[32:]:
        value = ((value ^ byte) * 1099511628211) & 0xffffffffffffffff
    assert value == expected, 'payload_checksum'
    vertices = list(struct.iter_unpack('<10f', data[32:]))
    for vertex in vertices:
        assert all(math.isfinite(v) for v in vertex), 'nonfinite_vertex'
        assert all(abs(v) <= 2 for v in vertex[:3]), 'position_out_of_bounds'
        assert abs(sum(v * v for v in vertex[3:6]) - 1) <= .01, 'invalid_normal'
        assert all(0 <= v <= 1 for v in vertex[6:]), 'invalid_color_or_sway'
    low = [min(v[i] for v in vertices) for i in range(3)]
    high = [max(v[i] for v in vertices) for i in range(3)]
    assert abs(low[1]) <= .025 and high[1] >= .001, 'invalid_ground_bounds'
    assert high[0] - low[0] >= .001 and high[2] - low[2] >= .001, 'invalid_ground_bounds'
    for i in range(0, count, 3):
        a, b, c = vertices[i:i + 3]
        u = [f32(b[k] - a[k]) for k in range(3)]
        v = [f32(c[k] - a[k]) for k in range(3)]
        cross = [f32(f32(u[1] * v[2]) - f32(u[2] * v[1])),
                 f32(f32(u[2] * v[0]) - f32(u[0] * v[2])),
                 f32(f32(u[0] * v[1]) - f32(u[1] * v[0]))]
        area = f32(f32(f32(cross[0] * cross[0]) + f32(cross[1] * cross[1])) + f32(cross[2] * cross[2]))
        assert area > f32(1e-16), ('degenerate_triangle', i // 3)
    return dict(file=path.name, vertices=count, triangles=count // 3,
                sha256=hashlib.sha256(data).hexdigest())


def main():
    results = [validate(FOLDER / (name + '.sgmesh')) for name in ['plant-fiber', 'clay', 'mushroom']]
    print('GATHERABLE_GAME_FORMAT_OK', json.dumps(results), flush=True)


if __name__ == '__main__':
    main()
