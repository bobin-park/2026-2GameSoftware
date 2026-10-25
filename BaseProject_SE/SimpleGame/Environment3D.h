#pragma once
#include "SceneGraph.h"
#include "LakeGeometry.h"
#include "Dependencies/glew.h"
#include <array>
#include <vector>

namespace tutorial
{
enum class EnvironmentModel
{
    House,
    Tree,
    Rock,
    Bush,
    Chest,
    Cooking,
    Garden,
    Lantern,
    Count
};

inline EnvironmentModel EnvironmentModelForSprite(const std::string& name,
                                                  int cell,
                                                  float size,
                                                  int biomeProp = -1)
{
    if (cell == 12)
        return EnvironmentModel::House;
    if (cell == 13)
        return EnvironmentModel::Lantern;
    if (cell == 10)
        return biomeProp >= 0 && size <= 3 ? EnvironmentModel::Bush : EnvironmentModel::Tree;
    if (cell == 11 && (name.find("cell/") == 0 || name.find("resource/") == 0 || name.find("stream/") == 0 ||
                       name == "stone"))
        return EnvironmentModel::Rock;
    return EnvironmentModel::Count;
}

// Shared, bounded, low-poly volume meshes. No per-Actor or per-chunk GPU cache.
class Environment3D
{
public:
    Environment3D() = default;
    ~Environment3D();
    Environment3D(const Environment3D&) = delete;
    Environment3D& operator=(const Environment3D&) = delete;
    bool Initialize();
    void Shutdown();
    void Clear();
    void Queue(EnvironmentModel kind,
               const SceneMatrix& actor,
               Vec3 position,
               float scale,
               Color tint = {1, 1, 1},
               bool preview = false);
    void Render(const float* viewProjection, Vec3 light, float daylight);
    void SetLake(const LakeGeometry::Cells& cells, std::uint32_t seed, const SceneMatrix& transform);

private:
    using Vertex = LakeVertex;

    struct Instance
    {
        float matrix[16];
        float tint[4];
    };

    static constexpr size_t ModelCount = size_t(EnvironmentModel::Count);
    std::array<std::vector<Instance>, ModelCount * 2> batches;
    std::array<GLint, ModelCount> first{};
    std::array<GLsizei, ModelCount> count{};
    std::vector<Vertex> vertices;
    void Triangle(Vec3 a, Vec3 b, Vec3 c, Color color);
    void Box(Vec3 center, Vec3 size, Color color);
    void Crown(Vec3 center, Vec3 size, Color color);
    GLuint program = 0, vao = 0, mesh = 0, instances = 0;
    GLint matrixLocation = -1, lightLocation = -1, daylightLocation = -1;
    size_t queued = 0;
    GLuint lakeVao = 0, lakeBuffer = 0;
    GLsizei lakeVertexCount = 0;
    bool lakeReady = false;
    bool lakeVisible = false;
    std::uint32_t lakeSeed = 0;
    LakeGeometry::Cells lakeCells{};
    SceneMatrix lakeTransform;
};
} // namespace tutorial
