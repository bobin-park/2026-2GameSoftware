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

struct LakeSurface
{
    float opacity;
    float waterDepth; // Negative for banks and stones; below -2 encodes reed bend weight.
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
        // Blend radial footprints so adjoining cells form one continuous shoreline.
        float density = 0.f;
        for (int iz = std::max(0, cz - 1); iz <= std::min(side - 1, cz + 1); ++iz)
        {
            for (int ix = std::max(0, cx - 1); ix <= std::min(side - 1, cx + 1); ++ix)
            {
                if (cells[iz * side + ix] != 2)
                {
                    continue;
                }
                const float dx = x + GeneratedWorld::HalfSize - (ix * 4 + 2);
                const float dz = z + GeneratedWorld::HalfSize - (iz * 4 + 2);
                const float weight = std::max(0.f, 1.f - (dx * dx + dz * dz) / 16.f);
                density += weight * weight * weight;
            }
        }
        const float phase = float(seed % 65521) * .017f;
        const float variation = .018f * std::sin(x * .83f + z * .31f + phase)
                                + .012f * std::sin(z * 1.13f - phase);
        return (density - .44f + variation) * 4.f;
    }

    static std::vector<LakeVertex> Build(const Cells& cells, std::uint32_t seed,
                                         std::vector<LakeSurface>* surface = nullptr)
    {
        if (surface)
        {
            surface->clear();
        }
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
        const float phase = float(seed % 65521) * .017f;
        const auto mossCover = [phase](Point point)
        {
            const float patch = std::sin(point.x * 1.31f + point.z * .58f + phase)
                                + .62f * std::sin(point.z * 2.27f - point.x * .46f - phase)
                                + .24f * std::sin(point.x * 4.7f + point.z * 3.1f);
            return std::max(0.f, std::min(1.f, .45f + patch * .62f));
        };

        const auto emit = [&](const Polygon& polygon, bool water)
        {
            const auto position = [&](Point point)
            {
                const float y = water ? -.07f + .007f * std::sin(point.x * .7f + point.z * .9f)
                                      : .025f - (point.field + .24f) * .32f;
                const float ridge = water ? 0.f : std::max(0.f, 1.f - std::abs(point.field + .23f) * 4.f)
                                                  * mossCover(point) * .028f;
                return Vec3{point.x, y + ridge, point.z};
            };
            for (size_t i = 1; i + 1 < polygon.size(); ++i)
            {
                Point points[] = {polygon[0], polygon[i], polygon[i + 1]};
                Vec3 a = position(points[0]), b = position(points[1]), c = position(points[2]);
                Vec3 u = b - a, v = c - a;
                Vec3 n{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
                float length = std::sqrt(n.x * n.x + n.y * n.y + n.z * n.z);
                if (length < .000001f)
                    continue;
                if (n.y < 0)
                {
                    std::swap(points[1], points[2]);
                    n = n * (-1);
                }
                n = n * (1 / length);
                for (Point point : points)
                {
                    const float depth = std::max(0.f, std::min(1.f, (point.field - .08f) / 1.65f));
                    const float shore = std::max(0.f, std::min(1.f, (point.field + .31f) / .41f));
                    Color color = water
                        ? Color{.34f - .18f * depth, .60f - .19f * depth, .56f - .09f * depth}
                        : Color{.56f - .23f * shore, .53f - .23f * shore, .36f - .15f * shore};
                    if (!water)
                    {
                        const float moss = mossCover(point) * (1.f - shore);
                        const float fleck = .5f + .5f * std::sin(point.x * 7.3f - point.z * 5.7f + phase);
                        color.r += moss * (.24f + .10f * fleck - color.r);
                        color.g += moss * (.39f + .14f * fleck - color.g);
                        color.b += moss * (.15f + .04f * fleck - color.b);
                    }
                    result.push_back({position(point), n, color});
                    if (surface)
                    {
                        const float fade = std::max(0.f, std::min(1.f, (point.field + .64f) / .40f));
                        surface->push_back({water ? 1.f : fade * fade * (3.f - 2.f * fade), water ? depth : -1.f});
                    }
                }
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
                if (std::max({samples[a].field, samples[b].field, samples[c].field, samples[d].field}) < -.95f)
                {
                    continue;
                }

                for (const auto& triangle : {Polygon{samples[a], samples[b], samples[c]},
                                             Polygon{samples[a], samples[c], samples[d]}})
                {
                    emit(clip(triangle, .08f, true), true);
                    Polygon bank = triangle;
                    for (Point& point : bank)
                    {
                        // Break up the outer lip without moving the waterline.
                        const float dry = std::max(0.f, std::min(1.f, (.08f - point.field) / .48f));
                        point.field += .13f * (mossCover(point) - .5f) * dry;
                    }
                    emit(clip(clip(bank, -.64f, true), -.24f, false), false);
                    emit(clip(clip(bank, -.24f, true), .22f, false), false);
                }
            }

        // Sparse details follow the same seeded contour and share the lake's mesh.
        const auto detailTriangle = [&](Vec3 a, Vec3 b, Vec3 c, Color color, bool reed = false)
        {
            const Vec3 u = b - a, v = c - a;
            Vec3 normal{u.y * v.z - u.z * v.y, u.z * v.x - u.x * v.z, u.x * v.y - u.y * v.x};
            const float length = std::sqrt(normal.x * normal.x + normal.y * normal.y + normal.z * normal.z);
            if (normal.y < 0.f)
            {
                normal = normal * -1.f;
                std::swap(b, c);
            }
            for (Vec3 vertex : {a, b, c})
            {
                result.push_back({vertex, normal * (1.f / length), color});
                if (surface)
                {
                    surface->push_back({1.f, reed ? -2.f - std::max(0.f, vertex.y - a.y) : -1.f});
                }
            }
        };
        for (int cell = 0; cell < GeneratedWorld::CellCount; ++cell)
        {
            if (cells[cell] != 2)
            {
                continue;
            }
            const Vec3 center{(cell % GeneratedWorld::Side) * 4.f + 2.f - GeneratedWorld::HalfSize, 0.f,
                              (cell / GeneratedWorld::Side) * 4.f + 2.f - GeneratedWorld::HalfSize};
            for (int detail = 0; detail < 2; ++detail)
            {
                const float angle = phase + cell * 2.399963f + detail * 2.43f;
                const Vec3 along{std::cos(angle), 0.f, std::sin(angle)};
                const Vec3 across{along.z, 0.f, -along.x};
                const Vec3 point = center + along * (detail == 0 ? 1.94f : 2.19f);
                const float edge = Field(cells, seed, point.x, point.z);
                if (edge > -.23f || edge < -.72f)
                {
                    continue;
                }
                const float bankHeight = .025f - (std::max(edge, -.64f) + .24f) * .32f;
                const Vec3 base = point + Vec3{0.f, bankHeight - .028f, 0.f};
                if (detail == 0)
                {
                    for (int blade = -1; blade <= 1; ++blade)
                    {
                        const Vec3 foot = base + across * (.062f * blade);
                        const Vec3 tip = foot + Vec3{0.f, .31f - .068f * std::abs(blade), 0.f} +
                                         along * (.068f + .024f * blade) + across * (.044f * blade);
                        detailTriangle(foot - across * .033f, foot + across * .033f, tip,
                                       {.34f + blade * .026f, .43f + blade * .024f, .20f}, true);
                    }
                }
                else
                {
                    const Vec3 crown = base + Vec3{0.f, .083f, 0.f} - along * .025f;
                    const Vec3 rim[] = {base + along * .14f, base + across * .10f,
                                        base - along * .12f, base - across * .086f};
                    for (int face = 0; face < 4; ++face)
                    {
                        detailTriangle(rim[face], rim[(face + 1) % 4], crown,
                                       face % 2 ? Color{.49f, .46f, .36f} : Color{.56f, .52f, .43f});
                    }
                }
            }
        }
        return result;
    }
};
} // namespace tutorial
