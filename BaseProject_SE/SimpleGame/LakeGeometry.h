#pragma once
#include "WorldManager.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace tutorial
{
struct LakeVertex
{
    Vec3 position, normal;
    Color color;
};

// Seeded rounded contours inside the existing blocked water cells. Does not mutate map topology.
class LakeGeometry
{
public:
    using Cells = std::array<unsigned char, GeneratedWorld::CellCount>;

    static float Field(const Cells& cells, std::uint32_t seed, float x, float z)
    {
        constexpr int side = GeneratedWorld::Side;
        const int cx = int(std::floor((x + GeneratedWorld::HalfSize) / 4));
        const int cz = int(std::floor((z + GeneratedWorld::HalfSize) / 4));
        const auto water = [&](int ix, int iz)
        {
            return ix >= 0 && ix < side && iz >= 0 && iz < side && cells[iz * side + ix] == 2;
        };
        if (!water(cx, cz))
            return -.45f;
        const float px = x - (-GeneratedWorld::HalfSize + cx * 4 + 2);
        const float pz = z - (-GeneratedWorld::HalfSize + cz * 4 + 2);
        const float phase = float(seed % 65521) * .017f;
        const float radius = 1.65f + .25f * (.5f + .5f * std::sin(phase + cx * 1.73f + cz * 2.31f));
        float field = 2;
        for (int direction : {-1, 1})
        {
            if (!water(cx + direction, cz))
                field = std::min(field, 2 - direction * px - (.16f + .10f * std::sin(z * .65f + phase)));
            if (!water(cx, cz + direction))
                field = std::min(field, 2 - direction * pz - (.16f + .10f * std::sin(x * .65f + phase)));
            for (int other : {-1, 1})
            {
                if (!water(cx + direction, cz) && !water(cx, cz + other) && direction * px > 2 - radius &&
                    other * pz > 2 - radius)
                {
                    const float dx = direction * px - (2 - radius);
                    const float dz = other * pz - (2 - radius);
                    field = std::min(field, radius - std::sqrt(dx * dx + dz * dz) - .12f);
                }
            }
        }
        return field;
    }

    static std::vector<LakeVertex> Build(const Cells& cells, std::uint32_t seed)
    {
        if (std::find(cells.begin(), cells.end(), 2) == cells.end())
            return {};

        struct Point
        {
            float x, z, field;
        };

        using Polygon = std::vector<Point>;
        const auto clip = [](const Polygon& input, float edge, bool above)
        {
            Polygon output;
            if (input.empty())
                return output;
            Point previous = input.back();
            for (Point current : input)
            {
                const bool a = above ? previous.field >= edge : previous.field <= edge;
                const bool b = above ? current.field >= edge : current.field <= edge;
                if (a != b)
                {
                    const float t = (edge - previous.field) / (current.field - previous.field);
                    output.push_back({previous.x + (current.x - previous.x) * t,
                                      previous.z + (current.z - previous.z) * t,
                                      edge});
                }
                if (b)
                    output.push_back(current);
                previous = current;
            }
            return output;
        };
        std::vector<LakeVertex> result;
        const auto emit = [&](const Polygon& polygon, bool water)
        {
            const auto position = [&](Point point)
            {
                const float y = water ? -.07f + .007f * std::sin(point.x * .7f + point.z * .9f)
                                      : .065f - (point.field + .34f) * .42f;
                return Vec3{point.x, y, point.z};
            };
            for (size_t i = 1; i + 1 < polygon.size(); ++i)
            {
                Vec3 a = position(polygon[0]), b = position(polygon[i]), c = position(polygon[i + 1]);
                Vec3 u = b - a, v = c - a;
                Vec3 n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
                float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
                if (length < .000001f)
                    continue;
                if (n.y < 0)
                {
                    std::swap(b, c);
                    n = n * (-1);
                }
                n = n * (1 / length);
                const Color color = water ? Color{.23f, .48f, .51f} : Color{.55f, .5f, .32f};
                for (Vec3 p : {a, b, c})
                    result.push_back({p, n, color});
            }
        };
        constexpr int resolution = GeneratedWorld::Side * 8;
        std::vector<Point> samples((resolution + 1) * (resolution + 1));
        for (int z = 0; z <= resolution; ++z)
            for (int x = 0; x <= resolution; ++x)
            {
                const float px = -GeneratedWorld::HalfSize + x * .5f,
                            pz = -GeneratedWorld::HalfSize + z * .5f;
                samples[z * (resolution + 1) + x] = {px, pz, Field(cells, seed, px, pz)};
            }
        for (int z = 0; z < resolution; ++z)
            for (int x = 0; x < resolution; ++x)
            {
                const int a = z * (resolution + 1) + x, b = a + 1, c = a + resolution + 2,
                          d = a + resolution + 1;
                for (const auto& triangle : {Polygon{samples[a], samples[b], samples[c]},
                                             Polygon{samples[a], samples[c], samples[d]}})
                {
                    emit(clip(triangle, .08f, true), true);
                    emit(clip(clip(triangle, -.34f, true), .22f, false), false);
                }
            }
        return result;
    }
};
} // namespace tutorial
