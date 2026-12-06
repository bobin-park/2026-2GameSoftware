#pragma once
#include "HarvestableObject.h"
#include "SceneGraph.h"
#include "HumanNPC.h"
#include "TimeWeatherManager.h"
#include <functional>
#include <map>
#include <string>
#include <vector>

namespace tutorial
{
enum class BasicResourceKind
{
    Rock,
    Tree,
    FruitTree
};

enum class Biome
{
    Desert,
    Grassland,
    Forest
};

constexpr Biome BiomeFromRoll(unsigned roll)
{
    return roll % 100 < 20 ? Biome::Desert : roll % 100 < 70 ? Biome::Grassland : Biome::Forest;
}

enum class PlacementFailure
{
    None,
    InvalidGround,
    OutsideBase,
    Lake,
    Resource,
    Facility,
    Player,
    Resident,
    Portal,
    Capacity,
    UtilityCapacity,
    GardenCapacity,
    Tutorial,
    Unloaded,
    ItemUnavailable
};

struct ChunkCoordinate
{
    int x = 0, z = 0;
    bool operator<(const ChunkCoordinate& other) const;
};

struct StreamResource
{
    std::string id;
    BasicResourceKind kind;
    HarvestableObject harvest;
};

struct WorldChunk
{
    ChunkCoordinate coordinate;
    std::string id;
    std::vector<Vec3> tiles;
    Color groundColor;
    Biome biome = Biome::Grassland;
    Vec3 lakeCenter;
    float lakeRadius = 0;
    int lakeShape = -1;
    std::vector<StreamResource> resources;
    std::vector<HumanNPC> humans;
};

class InfiniteWorldManager
{
    friend class SaveSystem;

public:
    static constexpr int TilesPerChunk = 8;
    static constexpr float TileSize = 4;
    static constexpr float ChunkSize = 32;
    void Reset(std::uint32_t seed, bool lakes = false, bool variedLakes = true,
               bool biomeResources = false, bool exclusiveResources = false, bool lakeSeaweed = false,
               float resourceScatter = 0.f, bool desertOases = false, bool lakeSnails = false);
    static const std::vector<Vec3>& LakeOffsets(int shape);

    void SetTutorialGuidance(bool enabled)
    {
        tutorialGuidance = enabled;
    }

    void Update(Vec3 player, SceneGraph& scene, ActorId root,
                Season season = TimeWeatherManager::Instance().State().season);
    void Suspend(SceneGraph& scene);
    bool Loaded(Vec3 position) const;
    bool CanWalk(Vec3 position) const;
    bool IsLakeWater(Vec3 position) const;
    PlacementFailure CheckFacilityPlacement(Vec3 position, bool restoring) const;
    bool CanHarvest(const StreamResource& resource, Vec3 from, Vec3 head, const SceneGraph& scene) const;
    HarvestResult Harvest(const std::string& id,
                          Vec3 from,
                          Vec3 head,
                          std::uint64_t strike,
                          int damage,
                          StatComponent& stats,
                          Inventory& inventory,
                          SceneGraph& scene,
                          bool dropWood = false,
                          ResourceItem* struckItem = nullptr,
                          double now = 0);
    void RefreshFruit(double now);
    const std::map<ChunkCoordinate, WorldChunk>& Chunks() const;
    int UpdateHumans(float seconds,
                     Vec3 player,
                     bool playerAlive,
                     SceneGraph& scene,
                     float vision = 12,
                     const std::function<void(MonsterSpecies, Vec3)>& onVenomKill = {},
                     const std::function<void(MonsterSpecies, bool, Vec3)>& onAttack = {},
                     const std::string& dialogueResidentId = {});
    HumanNPC* FindHuman(const std::string& id);
    const HumanNPC* FindHuman(const std::string& id) const;
    std::string NearestCivilian(Vec3 player, const SceneGraph& scene) const;
    std::string InteractHuman(const std::string& id,
                              Vec3 player,
                              Inventory& inventory,
                              const SceneGraph& scene);
    bool HitHuman(const std::string& id,
                  Vec3 player,
                  Vec3 head,
                  std::uint64_t strike,
                  int damage,
                  StatComponent& stats,
                  SceneGraph& scene,
                  bool applyVenom = false);
    static ChunkCoordinate Coordinate(Vec3 position);
    static Biome BiomeForChunk(std::uint32_t seed, ChunkCoordinate coordinate);
    static Color GroundColor(std::uint32_t seed, ChunkCoordinate coordinate, Biome biome);
    static bool IsResourceTile(std::uint32_t seed, int tileX, int tileZ);
    static Vec3 ResourceOffset(std::uint32_t seed, int tileX, int tileZ, float maximumOffset);
    static bool OutsideVillageMap(Vec3 position);
    static Vec3 NextStep(Vec3 from, Vec3 to, const std::function<bool(Vec3)>& canWalk);

private:
    bool biomeResourcesEnabled = false;
    bool exclusiveResourcesEnabled = false;
    bool lakeSeaweedEnabled = false;
    float resourceScatter = 0.f;
    bool desertOasesEnabled = false;
    bool lakeSnailsEnabled = false;
    bool lakesEnabled = false;
    bool variedLakesEnabled = false;
    bool tutorialGuidance = false;
    WorldChunk Generate(ChunkCoordinate coordinate, bool countLoad, Season season = Season::Spring) const;
    void Attach(WorldChunk& chunk, SceneGraph& scene, ActorId root);
    std::uint32_t seed = 0;
    unsigned nocturnalRegrowthDay = 0;
    bool checkedNocturnalRegrowth = false;
    Vec3 previousPlayer;
    Vec3 direction;
    std::map<ChunkCoordinate, WorldChunk> active;
    // Only modified resources survive unload; geometry and untouched resources do not.
    std::map<std::string, HarvestableObject> changed;
    std::map<std::string, HumanNPC> changedHumans;
};
} // namespace tutorial
