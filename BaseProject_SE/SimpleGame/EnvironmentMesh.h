#pragma once
#include "SceneTypes.h"
#include <cstddef>
#include <cstdint>
#include <iosfwd>
#include <string>
#include <vector>

namespace tutorial
{
// CPU/GPU layout for v2. Legacy v1 files are expanded with material=-1 (vertex color only).
// The lake keeps its independent nine-float layout. Neither format contains skinning data.
struct EnvironmentVertex
{
    Vec3 position, normal;
    Color color;
    float sway = 0;
    float uv[2]{};
    Vec3 tangent{1, 0, 0};
    float tangentSign = 1;
    float material = -1;
};

static_assert(sizeof(EnvironmentVertex) == 17 * sizeof(float), "Environment vertex stride changed");
static_assert(offsetof(EnvironmentVertex, sway) == 9 * sizeof(float), "Environment sway offset changed");
static_assert(offsetof(EnvironmentVertex, uv) == 10 * sizeof(float), "Environment UV offset changed");
static_assert(offsetof(EnvironmentVertex, tangent) == 12 * sizeof(float),
              "Environment tangent offset changed");
static_assert(offsetof(EnvironmentVertex, material) == 16 * sizeof(float),
              "Environment material offset changed");

struct EnvironmentMeshData
{
    std::vector<EnvironmentVertex> vertices;
    Vec3 minimum, maximum;
    std::uint32_t version = 0;
    std::uint64_t checksum = 0;
};

class EnvironmentMesh
{
public:
    static constexpr std::uint32_t Version = 2;
    static constexpr std::uint32_t Stride = 68;
    // Indices 0–4 use texture arrays. Index 5 is the pillbug's procedural cuticle.
    static constexpr std::uint32_t MaterialCount = 6;
    static constexpr std::uint32_t MaximumVertices = 90000;
    static constexpr std::size_t HeaderBytes = 32;

    // Both calls leave destination untouched on failure. No GL objects or gameplay state are involved.
    enum class Bounds { GroundProp, Resident, Face };
    static bool Read(std::istream& input, EnvironmentMeshData& destination, std::string& error,
                     Bounds bounds = Bounds::GroundProp);
    static bool Load(const std::wstring& path, EnvironmentMeshData& destination, std::string& error,
                     Bounds bounds = Bounds::GroundProp);
};
} // namespace tutorial
