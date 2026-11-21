#pragma once
#include "SceneTypes.h"
#include <array>
#include <cstdint>
#include <vector>

namespace tutorial
{
enum class WorldLayer : unsigned char
{
    Village,
    Riverside,
    Wilderness
};

enum class WorldTerrain
{
    Ring,
    RingWithLakes,
    Natural,
    SharedBiome,
    StreamLakes,
    VariedLakes,
    BiomeResources,
    ExclusiveBiomeResources,
    LakeSeaweed,
    BiomeScenery,
    ScatteredResources,
    WiderResourceScatter,
    DesertOases,
    LakeSnails,
    CampsiteOnly
};

struct GeneratedWorld
{
    static constexpr int Side = 25;
    static constexpr int CellCount = Side * Side;
    static constexpr float CellSize = 4.f;
    static constexpr float HalfSize = Side * CellSize * .5f;
    std::uint32_t seed = 0;
    // Compatibility tile IDs: ground=0, rock=1, water=2, house=3.
    std::array<unsigned char, CellCount> cells{};
    std::array<WorldLayer, CellCount> layers{};
    std::vector<int> houseCells;
    std::uint32_t carvedCells = 0;
};

// CPU-only generation service. The caller owns the returned map snapshot.
class WorldManager
{
public:
    GeneratedWorld Generate(std::uint32_t seed,
                            bool legacyStart = false,
                            WorldTerrain terrain = WorldTerrain::CampsiteOnly) const;

    static Vec3 StarterFirePosition()
    {
        return {-GeneratedWorld::CellSize, 0, 0};
    }

    static bool Connected(const std::array<unsigned char, GeneratedWorld::CellCount>& cells);
    static bool RepairConnectivity(GeneratedWorld& map);
    static Vec3 CellCenter(int index);
    static int CellIndex(Vec3 position);
    static const char* LayerName(WorldLayer layer);

private:
    static std::array<bool, GeneratedWorld::CellCount> Reachable(
        const std::array<unsigned char, GeneratedWorld::CellCount>& cells);
};
} // namespace tutorial
