#pragma once
#include "HarvestableObject.h"
#include "SceneGraph.h"
#include "HumanNPC.h"
#include "TimeWeatherManager.h"
#include "VillageEconomy.h"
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
    bool loose = false;
};

struct ResidentCombatTarget
{
    size_t index;
    Vec3 position;
    const WorldDevelopment::VillageDefense* protection = nullptr;
};

using MonsterGrowthObserver = std::function<void(const HumanNPC&, WorldDevelopment::LifeEvent)>;

struct StreamVillage
{
    enum class Facility { Fire, Rack, Shelf, Chair, Lantern, Fence, House, Garden, Bucket };
    struct Prop
    {
        Facility kind;
        Vec3 position;
        float scale;
        float yaw;
        int stage;
        ActorCollider collider;
        int replacedAtStage = 0;

        bool Active(std::int64_t projects) const
        {
            return projects >= stage && (replacedAtStage == 0 || projects < replacedAtStage);
        }
    };
    static constexpr size_t MayorSlot = 4;
    static constexpr size_t ResidentCount = 7;
    static constexpr size_t RecruitLimit = 20;
    static constexpr float HouseHalfSize = 1.75f;
    static constexpr float HouseRenderSize = 5.37f;
    static constexpr float ChestHalfSize = .55f;
    static constexpr int PavingStep = 2;
    static constexpr int InitialPavingRadius = 6;
    static constexpr int ExpandedPavingRadius = 7;
    std::vector<Vec3> houses;
    Vec3 center{};

    std::vector<Prop> props;
    std::vector<Vec3> paving;
    bool Blocks(Vec3 point, float clearance, std::int64_t projects = 0) const;
};

struct StreamVillageEconomy : VillageEconomy
{
    struct Worker
    {
        ResourceItem item = ResourceItem::Count;
        ResidentCargo cargo = ResidentCargo::Gathered;
        VillageWorkMotion production;
        std::int64_t lastMeal = -1;
        std::int64_t lastWork = -1;
        bool pickaxe = false;
        bool axe = false;
        bool weapon = false;
        bool armor = false;
    };
    std::vector<Worker> workers = std::vector<Worker>(StreamVillage::ResidentCount);
    std::vector<std::string> recruits;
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
    StreamVillage village;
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
                Season season = TimeWeatherManager::Instance().State().season, double elapsed = 0.);
    void SetResidentBaseline(std::int64_t xp) { residentBaseline = xp; }
    void EnableVillages(bool spacedLayout = true)
    {
        villagesEnabled = true;
        spacedVillageLayout = spacedLayout;
    }
    const StreamVillageEconomy* VillageEconomyAt(ChunkCoordinate coordinate) const;
    void GrantVillageDebugLevels(SceneGraph& scene);
    static WorldDevelopment::ResidentProfession VillageProfession(const HumanNPC& npc);
    std::string FindVillageRecruit(const HumanNPC& mayor, bool affordableOnly = false,
                                  const std::string& busyResident = {}) const;
    size_t AvailableRecruitSlot(const StreamVillageEconomy& economy) const;
    bool RecruitHunter(const HumanNPC& mayor, const std::string& hunterId, SceneGraph& scene);
    enum class VillageRecruitment { None, Hunter, Emergency };
    VillageRecruitment RecruitForVillageVacancy(SceneGraph& scene, const std::string& busyResident);
    std::int64_t GrowthBaseline(double elapsed) const;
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
    void RefreshFruit(double now, SceneGraph& scene);
    bool PickUpLooseSupply(Vec3 player, Inventory& inventory, SceneGraph& scene, ResourceItem& item, Vec3& location);
    const std::map<ChunkCoordinate, WorldChunk>& Chunks() const;
    static constexpr unsigned BossArrivalKills = 10;
    static constexpr int BossArrivalDays = 3;
    struct BossArrivalProgress
    {
        unsigned kills = 0;
        double hoursUntilEligible = 0.;
        bool inProgress = false;
    };
    std::array<BossArrivalProgress, 2> BossArrivals() const;
    bool ConsumeBossAppearance();
    struct BossEntrance
    {
        static constexpr float Duration = 1.15f;
        Vec3 position{};
        float remaining = 0.f;
        unsigned style = 0;
    };
    const std::array<BossEntrance, 3>& BossEntrances() const { return bossEntrances; }
    void AdvanceBossEntrances(float dt);
#ifndef NDEBUG
    const char* SpawnDebugBoss(Vec3 position, SceneGraph& scene);
    const WorldChunk* DebugBossChunk() const;
    void RaiseDebugActorLevels(int minimumLevel);
#endif
    int UpdateHumans(float seconds,
                     Vec3 player,
                     bool playerAlive,
                     SceneGraph& scene,
                     float vision = 20.f,
                     const std::function<void(MonsterSpecies, Vec3)>& onVenomKill = {},
                     const std::function<void(MonsterSpecies, bool, Vec3)>& onAttack = {},
                     const std::string& dialogueResidentId = {},
                     const std::vector<ResidentCombatTarget>& residents = {},
                     const std::function<bool(size_t, int, const HumanNPC&)>& onResidentHit = {},
                     const MonsterGrowthObserver& onGrowth = {}, bool* playerPoisoned = nullptr,
                     const std::function<void(const HumanNPC&)>& onSeasonalBossDefeated = {},
                     const std::function<void(const HumanNPC&, const HumanNPC&, bool)>& onResidentCombat = {},
                     const std::function<bool(Vec3, Vec3, Vec3&, ResourceItem&)>& onDroppedSupply = {});
    bool DamageMonster(const std::string& id, int damage, SceneGraph& scene, bool interruptAttack = true);
    HumanNPC* FindHuman(const std::string& id);
    HumanNPC* NearestHuntTarget(Vec3 position, const SceneGraph& scene);
    const HumanNPC* FindHuman(const std::string& id) const;
    std::string NearestCivilian(Vec3 player, const SceneGraph& scene) const;
    bool GiftCivilian(const std::string& id, Inventory& inventory, int slot, int& gain);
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
    static Vec3 LocalDetour(Vec3 from, Vec3 goal, const std::function<bool(Vec3)>& canWalk,
                            bool requireGoalConnection = false);
    static Vec3 CollisionEscape(Vec3 from, const std::function<bool(Vec3)>& canWalk);
    static constexpr float MovementStallSeconds = 1.f;

private:
    struct SeasonalBossRecord
    {
        double cycle = -1.;
        unsigned day = 0;
        int health = 0;
        bool firstWave = false;
        bool enragedWave = false;
        unsigned kills = 0;
        double nextAppearance = 0.;
    };
    std::array<SeasonalBossRecord, 2> seasonalBosses{};
    SeasonalBossRecord debugBossRecord;
    bool bossAppearancePending = false;
    std::array<BossEntrance, 3> bossEntrances{};
    void UpdateSeasonalBosses(Vec3 player, SceneGraph& scene);
    void SpawnBossMinions(WorldChunk& chunk, HumanNPC& boss, SceneGraph& scene, unsigned count);
    bool UpdateSeasonalBoss(HumanNPC& boss, float seconds, Vec3 player, bool playerInDanger,
                            SceneGraph& scene, int& damage, bool* playerPoisoned);
    void RecordSeasonalBossHealth(const HumanNPC& boss);
    bool biomeResourcesEnabled = false;
    bool exclusiveResourcesEnabled = false;
    bool lakeSeaweedEnabled = false;
    float resourceScatter = 0.f;
    bool desertOasesEnabled = false;
    bool lakeSnailsEnabled = false;
    bool lakesEnabled = false;
    bool villagesEnabled = false;
    bool spacedVillageLayout = true;
    bool variedLakesEnabled = false;
    bool tutorialGuidance = false;
    WorldChunk Generate(ChunkCoordinate coordinate, bool countLoad, Season season = Season::Spring) const;
    void GenerateVillage(WorldChunk& chunk) const;
    void SyncVillageFacilities(const WorldChunk& chunk, SceneGraph& scene) const;
    bool UpdateVillageRest(WorldChunk& chunk, HumanNPC& npc, SceneGraph& scene, float dt);
    bool UpdateVillageGarden(WorldChunk& chunk, HumanNPC& npc, const SceneGraph& scene, float dt,
                             const MonsterGrowthObserver& onGrowth);
    bool UpdateVillageExpedition(const WorldChunk& chunk, HumanNPC& npc, const SceneGraph& scene,
                                 std::int64_t day, float dt);
    bool UpdateVillageWork(WorldChunk& chunk, HumanNPC& npc, SceneGraph& scene, std::int64_t day,
                           const MonsterGrowthObserver& onGrowth, bool recoveryOnly = false);
    void Attach(WorldChunk& chunk, SceneGraph& scene, ActorId root);
    void ScheduleMonsterRespawn(HumanNPC& npc);
    void RespawnMonsters(Vec3 player, SceneGraph& scene);
    bool UpdateLifeForage(HumanNPC& npc, SceneGraph& scene, std::int64_t day,
                          float seconds, int& searches, const MonsterGrowthObserver& onGrowth,
                          StreamVillageEconomy::Worker* worker = nullptr);
    void AwardWorldActorGrowth(HumanNPC& npc, WorldDevelopment::LifeEvent event, const MonsterGrowthObserver& onGrowth);
    std::int64_t residentBaseline = 0;
    double spawnClock = 0.;
    double nextSpawnScan = 0.;
    float bossSpawnScan = 0.f;
    std::uint32_t seed = 0;
    unsigned nocturnalRegrowthDay = 0;
    bool checkedNocturnalRegrowth = false;
    Vec3 previousPlayer;
    Vec3 direction;
    std::map<ChunkCoordinate, WorldChunk> active;
    std::map<ChunkCoordinate, StreamVillageEconomy> villageEconomies;
    std::map<std::string, ChunkCoordinate> recruitedHunterHomes;
    // Only modified resources survive unload; geometry and untouched resources do not.
    std::map<std::string, HarvestableObject> changed;
    std::map<std::string, HumanNPC> changedHumans;
};
} // namespace tutorial
