#include "stdafx.h"
#include "FirstLevel.h"
#include "DayNightShadowController.h"
#include "Profiler.h"
#include "TimeWeatherManager.h"
#include "TreeHarvestRewards.h"
#include <algorithm>
#include <chrono>
#include <iomanip>
#include <limits>
#include <queue>
#include <random>
#include <sstream>

namespace tutorial
{
constexpr float FirstLevel::CellSize;
constexpr float FirstLevel::HalfSize;
constexpr int AnimalNPC::RewardThresholds[];

namespace
{
const Vec3 houseApproachOffset{0.f, 0.f, 2.65f};
const Vec3 houseDoorOffset{0.f, 0.f, 1.72f};
}

void FirstLevel::RecordMonitorEvent(const char* category, std::string label, std::string detail)
{
    constexpr size_t limit = 100;
    if (monitorEvents.size() == limit)
    {
        monitorEvents.pop_front();
    }

    const auto& clock = TimeWeatherManager::Instance().State();
    const auto hour = static_cast<int>(clock.hour);
    const auto minutes = static_cast<int>(clock.hour * 60) % 60;
    const auto time = std::to_string(clock.dayOfYear + 1) + "일 " + std::to_string(hour) + ":" +
                      (minutes < 10 ? "0" : "") + std::to_string(minutes);
    monitorEvents.push_back({category, time + " · " + label, std::move(detail)});
}

void FirstLevel::RecordSurvivalHealthChange(int delta, const char* reason)
{
    constexpr size_t limit = 40;
    if (survivalHealthHistory.size() == limit)
    {
        survivalHealthHistory.pop_front();
    }

    const auto now = std::chrono::system_clock::now().time_since_epoch();
    const auto timestamp = std::chrono::duration_cast<std::chrono::milliseconds>(now).count();
    survivalHealthHistory.push_back({timestamp, delta, reason});
}

int PlayerStats::Attack() const
{
    return StatComponent::Attack() + charms * 2;
}

int PlayerStats::Defense() const
{
    return 2 + level - 1;
}

FirstLevel::FirstLevel(std::uint32_t initialSeed, bool legacyStart, WorldTerrain terrain) : seed(initialSeed)
{
    inventory.UsePlayerLayout();
    inventory.GiveStarterMaterials();
    Generate(seed, legacyStart, terrain);
}

Vec3 FirstLevel::CellCenter(int index) const
{
    return {-HalfSize + (index % Side + .5f) * CellSize, 0, -HalfSize + (index / Side + .5f) * CellSize};
}

int FirstLevel::CellIndex(Vec3 position) const
{
    if (!std::isfinite(position.x) || !std::isfinite(position.z) || position.x < -HalfSize ||
        position.x >= HalfSize || position.z < -HalfSize || position.z >= HalfSize)
        return -1;
    int x = int(std::floor((position.x + HalfSize) / CellSize));
    int z = int(std::floor((position.z + HalfSize) / CellSize));
    if (x < 0 || x >= Side || z < 0 || z >= Side)
        return -1;

    return z * Side + x;
}

bool FirstLevel::IsTreeObstacle(int index) const
{
    return Terrain() >= WorldTerrain::BiomeScenery
               ? groundBiomes[index] != Biome::Desert
               : layers[index] == WorldLayer::Wilderness && index % 3 != 0;
}

Vec3 FirstLevel::ObstaclePosition(int index) const
{
    return CellCenter(index) +
           InfiniteWorldManager::ResourceOffset(seed, index % Side, index / Side, ResourceScatter());
}

bool FirstLevel::Connected() const
{
    return WorldManager::Connected(cells);
}

Vec3 FirstLevel::BaseCampCenter()
{
    return {8192.f, 0.f, 8192.f};
}

bool FirstLevel::HasBaseCamp() const
{
    return baseCampEnabled;
}

bool FirstLevel::InBaseCamp(Vec3 position) const
{
    const Vec3 offset = position - BaseCampCenter();
    return baseCampEnabled && std::abs(offset.x) <= CurrentBaseCampHalfSize() &&
           std::abs(offset.z) <= CurrentBaseCampHalfSize();
}

void FirstLevel::EnableBaseCamp()
{
    if (baseCampEnabled)
    {
        return;
    }
    baseCampEnabled = true;
    const Vec3 center = BaseCampCenter();
    resources.emplace_back(ResourceItem::Wood, center + Vec3{-6.f, 0.f, 5.f});
    resources.emplace_back(ResourceItem::Stone, center + Vec3{6.f, 0.f, -4.f});
}

void FirstLevel::StartBaseTutorial()
{
    baseTutorial = {};
    baseTutorial.stage = BaseTutorialStage::Tools;
    // Two of each remain after making both tools. The first tree and rock supply the rest.
    inventory.Add(ResourceItem::Wood, 2);
    inventory.Add(ResourceItem::Stone, 2);
}

bool FirstLevel::ResidentOnSchedule(const AnimalNPC& animal, const TimeWeatherState& time) const
{
    return animal.Active(time) ||
           (baseTutorial.stage == BaseTutorialStage::Greeting && animal.species == AnimalSpecies::Rabbit);
}

void FirstLevel::RecordBaseTutorialHarvest(ResourceItem item, Vec3 position)
{
    if (baseTutorial.stage == BaseTutorialStage::Meal && InBaseCamp(position))
    {
        baseTutorial.wood = baseTutorial.wood || item == ResourceItem::Wood;
        baseTutorial.stone = baseTutorial.stone || item == ResourceItem::Stone;
    }
    if (baseTutorial.stage == BaseTutorialStage::NightExploration && !InBaseCamp(position) &&
        (item == ResourceItem::Banana || item == ResourceItem::Coconut || item == ResourceItem::Seaweed ||
         item == ResourceItem::Wood || item == ResourceItem::Stone || item == ResourceItem::Snail ||
         item == ResourceItem::Mushroom || item == ResourceItem::Clay || item == ResourceItem::PlantFiber ||
         item == ResourceItem::NightFlower))
    {
        baseTutorial.exploredHarvest = true;
    }
}

void FirstLevel::CompleteBaseGreeting(int gain)
{
    if (gain > 0 && baseTutorial.stage == BaseTutorialStage::Greeting)
    {
        baseTutorial.stage = BaseTutorialStage::Complete;
        questCompleteSoundPending = true;
        Profiler::Add(PerfCounter::TutorialTransitions);
    }
}

Vec3 FirstLevel::TravelHatch(Vec3 position) const
{
    return (InBaseCamp(position) ? BaseCampCenter() : Vec3{}) + Vec3{0.f, 0.f, -2.5f};
}

bool FirstLevel::NearTravelHatch(Vec3 position) const
{
    return baseCampEnabled && Distance(position, TravelHatch(position)) <= 2.8f;
}

float FirstLevel::CurrentBaseCampHalfSize() const
{
    return BaseCampHalfSize + 4.f * baseExpansion;
}

const BaseShopCost* FirstLevel::BaseExpansionCost() const
{
    static const BaseShopCost costs[MaximumBaseExpansion] = {
        {{{ResourceItem::Wood, 6}, {ResourceItem::Stone, 4}, {ResourceItem::Rope, 1}}},
        {{{ResourceItem::CoconutTreat, 1}, {ResourceItem::VenomSac, 2}, {ResourceItem::PillbugShell, 1}}},
    };
    return baseExpansion < MaximumBaseExpansion ? &costs[baseExpansion] : nullptr;
}

const std::array<BaseShopItem, 6>& FirstLevel::BaseShopItems(int category)
{
    static const std::array<BaseShopItem, 6> items[] = {
        {{
            {ResourceItem::WoodTile, {{{ResourceItem::Wood, 2}}}},
            {ResourceItem::MarbleTile, {{{ResourceItem::Stone, 3}, {ResourceItem::Clay, 1}}}},
            {ResourceItem::StoneTile, {{{ResourceItem::Stone, 2}}}},
            {ResourceItem::MosaicTile, {{{ResourceItem::Stone, 2}, {ResourceItem::Clay, 1}, {ResourceItem::Snail, 1}}}},
            {ResourceItem::ShellInlayTile, {{{ResourceItem::Clay, 1}, {ResourceItem::Snail, 1}}}},
            {ResourceItem::TealGlazedTile, {{{ResourceItem::Clay, 2}, {ResourceItem::Seaweed, 1}}}},
        }},
        {{
            {ResourceItem::WoodFence, {{{ResourceItem::Wood, 2}, {ResourceItem::Twig, 1}}}},
            {ResourceItem::StoneFence, {{{ResourceItem::Stone, 4}}}},
            {ResourceItem::WovenFence, {{{ResourceItem::Twig, 3}, {ResourceItem::PlantFiber, 2}}}},
            {ResourceItem::WoodenGate, {{{ResourceItem::Wood, 3}, {ResourceItem::Twig, 1}, {ResourceItem::Rope, 1}}}},
        }},
        {{
            {ResourceItem::Bed, {{{ResourceItem::Wood, 5}, {ResourceItem::PlantFiber, 6}, {ResourceItem::Rope, 2}}}},
            {ResourceItem::Tent, {{{ResourceItem::Twig, 5}, {ResourceItem::PlantFiber, 8}, {ResourceItem::Rope, 2}}}},
            {ResourceItem::SleepingBag, {{{ResourceItem::PlantFiber, 6}, {ResourceItem::Rope, 1}}}},
            {ResourceItem::FlowerPot, {{{ResourceItem::Clay, 2}, {ResourceItem::Stone, 1}}}},
            {ResourceItem::WoodenShelf, {{{ResourceItem::Wood, 4}, {ResourceItem::Twig, 2}}}},
            {ResourceItem::LowCabinet, {{{ResourceItem::Wood, 6}, {ResourceItem::Twig, 2}}}},
        }},
        {{
            {ResourceItem::WoodDiningTable, {{{ResourceItem::Wood, 5}, {ResourceItem::Twig, 2}}}},
            {ResourceItem::MarbleDiningTable, {{{ResourceItem::MarbleTile, 2}, {ResourceItem::Wood, 4}}}},
            {ResourceItem::PearlDiningTable, {{{ResourceItem::ShellInlayTile, 2}, {ResourceItem::Wood, 4}}}},
            {ResourceItem::WoodenChair, {{{ResourceItem::Wood, 3}, {ResourceItem::Twig, 1}}}},
        }},
        {{
            {ResourceItem::SingleSofa, {{{ResourceItem::Wood, 4}, {ResourceItem::PlantFiber, 5}}}},
            {ResourceItem::DoubleSofa, {{{ResourceItem::Wood, 7}, {ResourceItem::PlantFiber, 9}}}},
            {ResourceItem::RockingChair, {{{ResourceItem::Wood, 5}, {ResourceItem::Twig, 2}}}},
            {ResourceItem::TeaTable, {{{ResourceItem::Wood, 3}, {ResourceItem::Twig, 2}}}},
        }},
    };
    static_assert(sizeof(items) / sizeof(*items) == InventoryUILayout::ShopTabCount, "Shop tab count");
    return items[category];
}

bool FirstLevel::CanUseReturnButton(const World& world) const
{
    return !InBaseCamp(world.player) && CanUseHomeButton(world);
}

bool FirstLevel::CanUseHomeButton(const World& world) const
{
    return HasBaseCamp() && !world.paused && !world.journal &&
           world.dialogue.empty() && dialogueResident < 0 && dialogueVisitor.empty() &&
           humanInteractionTarget.empty() && !openStorage && !intro.speaking &&
           deathTimer <= 0 && stats.health > 0;
}

bool FirstLevel::TravelThroughHatch(World& world, bool shortcut)
{
    const bool leavingBase = InBaseCamp(world.player);
    if (shortcut ? !leavingBase : !NearTravelHatch(world.player))
    {
        return false;
    }

    if (leavingBase && (baseTutorial.stage == BaseTutorialStage::Tools ||
                        baseTutorial.stage == BaseTutorialStage::Meal))
    {
        Notify("도구와 첫 끼니를 준비하고 횃불을 받은 뒤 탐사를 나가세요.");
        return true;
    }
    TravelBetweenRegions(world, leavingBase);
    return true;
}

void FirstLevel::TravelBetweenRegions(World& world, bool leavingBase)
{
    if (!leavingBase)
    {
        infiniteWorld.Suspend(world.scene);
    }
    seat = {};
    giftExchange = {};
    pickupVisual = consumeVisual = 0;
    world.player = world.camera = leavingBase ? Vec3{} : BaseCampCenter();
    world.revealRequested = true;
    world.giraffe.Cancel();
    world.neckAction.Reset();
    world.moving = world.running = false;
    pendingPlacement = ResourceItem::Count;
    movingFurniture = 0;
    dragSlot = -1;
    craftingOpen = false;
    baseShopOpen = false;
    notebookOpen = false;
    if (!leavingBase && baseTutorial.stage == BaseTutorialStage::NightExploration &&
        baseTutorial.exploredHarvest)
    {
        baseTutorial.stage = BaseTutorialStage::Greeting;
        questCompleteSoundPending = true;
        Profiler::Add(PerfCounter::TutorialTransitions);
        Notify("아침이 되었습니다. 다시 탐사지역으로 나가 주민과 대화해 보세요.");
    }
    else if (leavingBase && baseTutorial.stage == BaseTutorialStage::NightExploration)
    {
        Notify("밤이 되었습니다. 횃불을 장착하세요. 밤에는 몬스터의 공격이 더 강해집니다.");
    }
    else
    {
        Notify(leavingBase ? "탐사지역에 도착했습니다." : "거점 마을에 도착했습니다.");
    }
}

static bool GateBlocks(const HomeFacility& gate, Vec3 position, bool open)
{
    const Vec3 delta = position - gate.position;
    const Vec3 local[] = {{delta.x, 0, delta.z}, {-delta.z, 0, delta.x},
                          {-delta.x, 0, -delta.z}, {delta.z, 0, -delta.x}};
    const Vec3 offset = local[gate.quarterTurns];
    if (!open)
    {
        return std::abs(offset.x) < 1.10f && std::abs(offset.z) < .28f;
    }
    const bool post = std::abs(std::abs(offset.x) - .90f) < .22f && std::abs(offset.z) < .23f;
    const bool leaf = std::abs(offset.x + .76f) < .22f && offset.z > -.16f && offset.z < 1.68f;
    return post || leaf;
}

static float FacilityApproachDistance(const HomeFacility& facility, Vec3 delta, float distance)
{
    const Vec3 size = FurnitureSize(facility.decoration).HalfSize(facility.quarterTurns);
    if (size.x <= 0.f || distance <= 0.f)
    {
        return 1.6f;
    }
    const float edge = std::min((size.x + .18f) / std::max(.001f, std::abs(delta.x / distance)),
                                (size.z + .18f) / std::max(.001f, std::abs(delta.z / distance)));
    return std::max(1.6f, edge);
}

bool FirstLevel::CanWalk(Vec3 p, bool legacyFurniture) const
{
    if (!std::isfinite(p.x) || !std::isfinite(p.z))
        return false;
    for (const auto& facility : home.facilities)
    {
        const Vec3 direction = p - facility.position;
        const Vec3 offset = facility.quarterTurns % 2 ? Vec3{direction.z, 0, direction.x} : direction;
        const auto furniture = FurnitureSize(facility.decoration);
        Vec3 halfSize = furniture.HalfSize();
        bool rectangular = furniture.scale != 1.f;
        float radius = 1.5f;
        if (legacyFurniture)
        {
            const auto item = facility.decoration;
            rectangular = IsDiningFurniture(item) || IsLoungeFurniture(item) ||
                          item == ResourceItem::WoodenShelf || item == ResourceItem::LowCabinet;
            halfSize = IsDiningFurniture(item) ? DiningFurnitureHalfSize(item)
                     : IsLoungeFurniture(item) ? LoungeFurnitureHalfSize(item) : Vec3{.74f, 0.f, .37f};
            if (item == ResourceItem::FlowerPot)
            {
                radius = .60f;
            }
        }
        const bool blocked = facility.decoration == ResourceItem::WoodenGate
                                 ? GateBlocks(facility, p, facility.gateOpen)
                             : IsFenceDecor(facility.decoration)
                                 ? std::abs(offset.x) < 1.12f && std::abs(offset.z) < .32f
                             : rectangular
                                 ? std::abs(offset.x) < halfSize.x + .10f &&
                                       std::abs(offset.z) < halfSize.z + .10f
                                 : Distance(p, facility.position) < radius;
        if (!IsFloorDecor(facility.decoration) && blocked)
        {
            const Actor* actor = collisionScene ? collisionScene->Find(facility.ActorName(seed)) : nullptr;
            if (!collisionScene || !actor || collisionScene->IsActive(actor->Id()))
            {
                return false;
            }
        }
    }
    if (baseCampEnabled)
    {
        const Vec3 offset = p - BaseCampCenter();
        if (std::abs(offset.x) <= CurrentBaseCampHalfSize() + 8.f && std::abs(offset.z) <= CurrentBaseCampHalfSize() + 8.f)
        {
            constexpr float bodyRadius = .4f;
            if (std::abs(offset.x) > CurrentBaseCampHalfSize() - bodyRadius ||
                std::abs(offset.z) > CurrentBaseCampHalfSize() - bodyRadius)
            {
                return false;
            }
            if (collisionScene)
            {
                return !collisionScene->Blocks(p);
            }
            return std::none_of(resources.begin(), resources.end(), [&](const auto& resource)
            {
                return resource.BlocksMovement() && Distance(p, resource.position) < 1.05f;
            });
        }
    }
    bool outside = InfiniteWorldManager::OutsideVillageMap(p);
    if (outside && !infiniteWorld.Loaded(p))
        return false;
    if (collisionScene)
        return !collisionScene->Blocks(p);
    if (outside)
        return infiniteWorld.CanWalk(p);
    for (const auto& resource : resources)
    {
        if (resource.BlocksMovement() && Distance(p, resource.position) < 1.05f)
        {
            return false;
        }
    }
    constexpr float radius = .4f;
    int index = CellIndex(p);
    if (index < 0)
        return false;

    // Account for body radius, not just the cell under the actor's center.
    for (int z = index / Side - 1; z <= index / Side + 1; ++z)
    {
        for (int x = index % Side - 1; x <= index % Side + 1; ++x)
        {
            if (x < 0 || x >= Side || z < 0 || z >= Side)
                continue;
            const int cell = z * Side + x;
            if (cells[cell] == 0)
                continue;

            if (cells[cell] == 1)
            {
                const bool replaced =
                    std::any_of(resources.begin(),
                                resources.end(),
                                [&](const auto& resource)
                                {
                                    return resource.KeepsTree() && CellIndex(resource.position) == cell;
                                });
                if (!replaced && Distance(p, ObstaclePosition(cell)) < .65f + radius)
                {
                    return false;
                }
                continue;
            }
            const Vec3 center = CellCenter(cell);
            const float dx = std::max(0.f, std::abs(p.x - center.x) - CellSize * .5f);
            const float dz = std::max(0.f, std::abs(p.z - center.z) - CellSize * .5f);
            if (dx * dx + dz * dz < radius * radius)
                return false;
        }
    }

    return true;
}

bool FirstLevel::ClearSegment(Vec3 from, Vec3 to) const
{
    int steps = std::max(1, int(std::ceil(Distance(from, to) / .2f)));
    for (int step = 0; step <= steps; ++step)
    {
        if (!CanWalk(from + (to - from) * (float(step) / steps)))
            return false;
    }

    return true;
}

void FirstLevel::EnsureResidentBiomes()
{
    constexpr int tiles = InfiniteWorldManager::TilesPerChunk;
    struct HabitatChunk
    {
        int x;
        int z;
        int openSites;
        bool reserved = false;
    };
    std::vector<HabitatChunk> chunks;
    for (int z = 0; z + tiles <= Side; z += tiles)
    {
        for (int x = 0; x + tiles <= Side; x += tiles)
        {
            int openSites = 0;
            for (int row = z; row < z + tiles; ++row)
            {
                for (int column = x; column < x + tiles; ++column)
                {
                    const int cell = row * Side + column;
                    openSites += cells[cell] == 0 && Distance(CellCenter(cell), {}) >= 12.f;
                }
            }
            chunks.push_back({x, z, openSites});
        }
    }
    std::stable_sort(chunks.begin(), chunks.end(), [](const HabitatChunk& a, const HabitatChunk& b)
    {
        return a.openSites > b.openSites;
    });

    constexpr int minimumSites = 16;
    const Biome habitats[] = {Biome::Forest, Biome::Grassland, Biome::Desert};
    std::vector<Biome> missing;
    // A large biome region can cover the entire central map. Keep one usable chunk
    // for each resident habitat before assigning unreserved chunks to missing biomes.
    for (const auto biome : habitats)
    {
        const auto existing = std::find_if(chunks.begin(), chunks.end(), [&](const HabitatChunk& chunk)
        {
            return chunk.openSites >= minimumSites && groundBiomes[chunk.z * Side + chunk.x] == biome;
        });
        if (existing == chunks.end())
        {
            missing.push_back(biome);
        }
        else
        {
            existing->reserved = true;
        }
    }
    for (const auto biome : missing)
    {
        const auto replacement = std::find_if(chunks.begin(), chunks.end(), [](const HabitatChunk& chunk)
        {
            return !chunk.reserved;
        });
        if (replacement == chunks.end())
        {
            break;
        }
        replacement->reserved = true;
        const int corner = replacement->z * Side + replacement->x;
        const auto coordinate = InfiniteWorldManager::Coordinate(CellCenter(corner));
        const auto color = InfiniteWorldManager::GroundColor(seed, coordinate, biome);
        for (int row = replacement->z; row < replacement->z + tiles; ++row)
        {
            for (int column = replacement->x; column < replacement->x + tiles; ++column)
            {
                const int cell = row * Side + column;
                groundBiomes[cell] = biome;
                groundColors[cell] = color;
            }
        }
    }
}

void FirstLevel::Generate(std::uint32_t newSeed, bool legacyStart, WorldTerrain terrain)
{
    GeneratedWorld generated = worldManager.Generate(newSeed, legacyStart, terrain);
    terrainGeneration = legacyStart ? WorldTerrain::Ring : terrain;
    legacyStartLayout = legacyStart;
    if (Terrain() == WorldTerrain::CampsiteOnly)
    {
        intro = StartingTutorial::SurvivalStart();
        intro.Next();
        welcomeActive = welcomeResin = welcomeStone = welcomeRepaired = welcomeComplete = false;
    }
    cookingConfirmation = 0;
    home = HomeBase{};
    openStorage = 0;
    pendingPlacement = ResourceItem::Count;
    movingFurniture = 0;
    collisionScene = nullptr;
    seed = generated.seed;
    cells = generated.cells;
    layers = generated.layers;
    if (SharesBiome())
    {
        constexpr int chunkTiles = InfiniteWorldManager::TilesPerChunk;
        for (int z = 0; z < Side; z += chunkTiles)
        {
            for (int x = 0; x < Side; x += chunkTiles)
            {
                const auto coordinate = InfiniteWorldManager::Coordinate(CellCenter(z * Side + x));
                const auto biome = InfiniteWorldManager::BiomeForChunk(seed, coordinate);
                const auto color = InfiniteWorldManager::GroundColor(seed, coordinate, biome);
                for (int row = z; row < std::min(Side, z + chunkTiles); ++row)
                {
                    for (int column = x; column < std::min(Side, x + chunkTiles); ++column)
                    {
                        groundColors[row * Side + column] = color;
                        groundBiomes[row * Side + column] = biome;
                    }
                }
            }
        }
    }
    infiniteWorld.SetTutorialGuidance(!intro.survivalMode && intro.Active());
    const bool biomeResources = Terrain() >= WorldTerrain::BiomeResources;
    const bool variedLakes = biomeResources || Terrain() == WorldTerrain::VariedLakes;
    infiniteWorld.Reset(seed,
                        variedLakes || Terrain() == WorldTerrain::StreamLakes,
                        variedLakes,
                        biomeResources,
                        Terrain() >= WorldTerrain::ExclusiveBiomeResources,
                        Terrain() >= WorldTerrain::LakeSeaweed,
                        ResourceScatter(),
                        Terrain() >= WorldTerrain::DesertOases,
                        Terrain() >= WorldTerrain::LakeSnails);
    grizzly = GrizzlyBoss{};
    grizzly.Reset(seed);
    // Three-tile-wide exits join the core map to the open streamed wilderness.
    for (int offset = -1; offset <= 1; ++offset)
    {
        int middle = Side / 2 + offset;
        cells[middle] = cells[(Side - 1) * Side + middle] = 0;
        cells[middle * Side] = cells[middle * Side + Side - 1] = 0;
    }
    if (Terrain() == WorldTerrain::CampsiteOnly)
    {
        EnsureResidentBiomes();
    }

    std::mt19937 random(seed);
    auto nearestGround = [&](Vec3 target)
    {
        int best = CellCount / 2;
        float distance = 1000000;
        for (int i = 0; i < CellCount; ++i)
        {
            const float candidate = Distance(CellCenter(i), target);
            if (cells[i] == 0 && candidate < distance)
            {
                best = i;
                distance = candidate;
            }
        }
        return CellCenter(best);
    };
    welcomeResinPosition = {};
    welcomeStonePosition = {};
    if (Terrain() != WorldTerrain::CampsiteOnly)
    {
        welcomeResinPosition = nearestGround({-24, 0, -12});
        welcomeStonePosition = nearestGround({20, 0, -16});
    }

    resources.clear();
    for (int kind = 0; kind < 4; ++kind)
    {
        bool aquatic = kind >= 2;
        for (int i = 0; i < CellCount; ++i)
        {
            if (cells[i] != (aquatic ? 2 : 1) || i % Side < 2 || i % Side >= Side - 2 || i / Side < 2 ||
                i / Side >= Side - 2)
                continue;
            bool used = false;
            for (const auto& resource : resources)
                used = used || CellIndex(resource.position) == i;
            if (used)
                continue;
            bool accessible = false;
            for (int neighbor : {i - 1, i + 1, i - Side, i + Side})
                accessible = accessible || cells[neighbor] == 0;
            if (!accessible)
                continue;
            resources.emplace_back(static_cast<ResourceItem>(kind),
                                   CellCenter(i) + Vec3{0, aquatic ? -.25f : 3.4f, 0});
            break;
        }
    }

    if (intro.Active())
    {
        const ResourceItem teachingItems[] = {ResourceItem::Banana,
                                              ResourceItem::Seaweed,
                                              ResourceItem::Seaweed,
                                              ResourceItem::Wood,
                                              ResourceItem::Wood,
                                              ResourceItem::Stone};
        std::vector<int> teachingSites;
        for (int i = 0; i < CellCount; ++i)
        {
            if (cells[i] == 0 && Distance(CellCenter(i), {}) >= (legacyStart ? 4.f : 8.f) &&
                Distance(CellCenter(i), {}) <= 18)
            {
                teachingSites.push_back(i);
            }
        }
        std::sort(teachingSites.begin(),
                  teachingSites.end(),
                  [&](int a, int b)
                  {
                      return Distance(CellCenter(a), {}) < Distance(CellCenter(b), {});
                  });
        for (size_t i = 0; i < 6 && i < teachingSites.size(); ++i)
        {
            const auto item = teachingItems[i];
            const float height = item == ResourceItem::Banana    ? 2.4f
                                 : item == ResourceItem::Seaweed ? -.25f
                                                                 : .8f;
            Vec3 position = CellCenter(teachingSites[i]);
            if (Terrain() >= WorldTerrain::LakeSeaweed && item == ResourceItem::Seaweed)
            {
                bool found = false;
                for (int cell = 0; cell < CellCount; ++cell)
                {
                    if (cells[cell] != 2)
                    {
                        continue;
                    }
                    const Vec3 water = CellCenter(cell);
                    for (Vec3 direction : {Vec3{1, 0, 0}, Vec3{-1, 0, 0}, Vec3{0, 0, 1}, Vec3{0, 0, -1}})
                    {
                        const int neighbor = CellIndex(water + direction * CellSize);
                        if (neighbor >= 0 && cells[neighbor] == 0)
                        {
                            const Vec3 tangent{-direction.z, 0, direction.x};
                            position = water + direction * 1.3f + tangent * (i == 1 ? -.55f : .55f);
                            found = true;
                            break;
                        }
                    }
                    if (found)
                    {
                        break;
                    }
                }
            }
            if (Terrain() >= WorldTerrain::BiomeScenery && item == ResourceItem::Stone)
            {
                int desertSite = -1;
                for (int cell = 0; cell < CellCount; ++cell)
                {
                    if (cells[cell] == 0 && groundBiomes[cell] == Biome::Desert)
                    {
                        desertSite = cell;
                        break;
                    }
                }
                if (desertSite < 0)
                {
                    continue; // Stone remains available in streamed desert chunks.
                }
                position = CellCenter(desertSite);
            }
            resources.emplace_back(item, position + Vec3{0, height, 0});
        }
    }
    // Append deterministic gather sites without changing tile topology or prior resource IDs.
    const ResourceItem additions[] = {ResourceItem::PlantFiber,
                                      ResourceItem::Twig,
                                      ResourceItem::Clay,
                                      ResourceItem::Mushroom,
                                      ResourceItem::Resin};
    for (int kind = 0; kind < 5; ++kind)
    {
        if (additions[kind] == ResourceItem::Twig || additions[kind] == ResourceItem::Resin)
        {
            continue;
        }
        int placed = 0;
        for (int offset = 0; offset < CellCount && placed < 12; ++offset)
        {
            const int cell = int((seed % CellCount + offset * 37u + kind * 71u) % CellCount);
            if (cells[cell] != 0 || layers[cell] == WorldLayer::Village || Distance(CellCenter(cell), {}) < 6)
            {
                continue;
            }
            bool occupied = false;
            for (const auto& other : resources)
            {
                occupied = occupied || CellIndex(other.position) == cell;
            }
            bool shoreline = false;
            for (int neighbor : {cell - 1, cell + 1, cell - Side, cell + Side})
            {
                if (neighbor >= 0 && neighbor < CellCount && cells[neighbor] == 2)
                {
                    shoreline = true;
                }
            }
            // Clay prefers shorelines; second half of the scan guarantees an accessible fallback.
            if (occupied || (kind == 2 && !shoreline && offset < CellCount / 2))
            {
                continue;
            }
            resources.emplace_back(additions[kind], CellCenter(cell) + Vec3{0, .5f, 0});
            ++placed;
        }
    }
    // Keep the existing coconut resource/slot, but make its palm visible near the new-game entry.
    // Only visuals/harvest position move onto an already connected ground tile; topology is unchanged.
    // Saved resource positions are restored by SaveSystem and are never migrated here.
    for (auto& resource : resources)
    {
        if (Terrain() == WorldTerrain::CampsiteOnly || resource.Item() != ResourceItem::Coconut)
        {
            continue;
        }
        int best = -1;
        float bestDistance = 1000000;
        for (int i = 0; i < CellCount; ++i)
        {
            const Vec3 site = CellCenter(i);
            if (cells[i] != 0 || Distance(site, {}) < 8 || Distance(site, {}) > 16 || std::abs(site.x) < 4 ||
                std::abs(site.z) < 4)
            {
                continue;
            }
            bool occupied = false;
            for (const auto& other : resources)
            {
                occupied = occupied || CellIndex(other.position) == i;
            }
            for (int neighbor : {i - 1, i + 1, i - Side, i + Side})
            {
                occupied = occupied || cells[neighbor] == 3;
            }
            const float distance = Distance(site, {8, 0, -8});
            if (!occupied && distance < bestDistance)
            {
                best = i;
                bestDistance = distance;
            }
        }
        if (best >= 0)
        {
            resource.position = CellCenter(best) + Vec3{0, 3.4f, 0};
        }
        break;
    }
    if (ResourceScatter() > 0)
    {
        for (auto& resource : resources)
        {
            const int cell = CellIndex(resource.position);
            if (cell >= 0 && !resource.Aquatic() && Distance(resource.position, {}) >= 6.f)
            {
                resource.position =
                    resource.position +
                    InfiniteWorldManager::ResourceOffset(seed, cell % Side, cell / Side, ResourceScatter());
            }
        }
    }
    if (Terrain() == WorldTerrain::CampsiteOnly)
    {
        // A new world starts in spring. Save loading restores these generated sites verbatim.
        std::minstd_rand seasonalRoll(seed ^ 0x5731u);
        const auto original = resources;
        resources.erase(std::remove_if(resources.begin(), resources.end(), [&](const HarvestableObject& resource)
            {
                return seasonalRoll() % 100 >= ResourceSeasonPercent(resource.Item(), Season::Spring);
            }), resources.end());
        for (const auto& resource : original)
        {
            if (ResourceSeasonPercent(resource.Item(), Season::Spring) <= 100 || seasonalRoll() % 2 != 0)
            {
                continue;
            }
            const int cell = CellIndex(resource.position);
            if (cell < 0)
            {
                continue;
            }
            for (int offset : {-1, 1, -Side, Side})
            {
                const int next = cell + offset;
                if (next < 0 || next >= CellCount || Distance(CellCenter(next), CellCenter(cell)) > CellSize ||
                    groundBiomes[next] != groundBiomes[cell] || cells[next] != cells[cell] ||
                    Distance(CellCenter(next), {}) < 6.f)
                {
                    continue;
                }
                const bool occupied = std::any_of(resources.begin(), resources.end(), [&](const HarvestableObject& other)
                    {
                        return CellIndex(other.position) == next;
                    });
                if (!occupied)
                {
                    const Vec3 point = resource.position + (CellCenter(next) - CellCenter(cell));
                    resources.emplace_back(resource.Item(), point);
                    break;
                }
            }
        }
    }
    if (Terrain() == WorldTerrain::CampsiteOnly)
    {
        int placed = 0;
        for (int offset = 0; offset < CellCount && placed < 4; ++offset)
        {
            const int cell = int((seed % CellCount + offset * 37u + 269u) % CellCount);
            const Vec3 point = CellCenter(cell);
            if (cells[cell] != 0 || groundBiomes[cell] != Biome::Grassland || Distance(point, {}) < 8.f)
            {
                continue;
            }
            if (std::any_of(resources.begin(), resources.end(), [&](const auto& resource)
                { return CellIndex(resource.position) == cell; }))
            {
                continue;
            }
            resources.emplace_back(ResourceItem::NightFlower, point);
            ++placed;
        }
        placed = 0;
        for (int offset = 0; offset < CellCount && placed < 8; ++offset)
        {
            const int cell = int((seed % CellCount + offset * 37u + 731u) % CellCount);
            const Vec3 point = CellCenter(cell);
            if (cells[cell] != 0 || groundBiomes[cell] != Biome::Grassland || Distance(point, {}) < 8.f)
            {
                continue;
            }
            const bool occupied = std::any_of(resources.begin(), resources.end(),
                                              [&](const HarvestableObject& resource)
                                              {
                                                  return CellIndex(resource.position) == cell;
                                              });
            if (!occupied)
            {
                resources.emplace_back(ResourceItem::Carrot, point);
                ++placed;
            }
        }
    }

    houses.clear();
    for (int cell : generated.houseCells)
        houses.push_back({CellCenter(cell), 3.8f, 3.8f, 3.2f, {.65f, .38f, .26f}});

    std::vector<int> candidates;
    for (int i = 0; i < CellCount; ++i)
    {
        float distance = Distance(CellCenter(i), {});
        if (cells[i] == 0 && distance >= 24 && distance <= 40)
            candidates.push_back(i);
    }
    std::shuffle(candidates.begin(), candidates.end(), random);
    for (size_t i = 0; i < herbSites.size(); ++i)
        herbSites[i] = CellCenter(candidates[i]);

    if (!legacyStart)
    {
        HomeFacility fire;
        fire.id = home.nextId++;
        fire.kind = FacilityKind::Campfire;
        fire.position = WorldManager::StarterFirePosition();
        fire.fuelSeconds = Terrain() == WorldTerrain::CampsiteOnly ? 120 : 60;
        home.facilities.push_back(fire);
    }

    enemies.clear();
    loot.clear();
    herbsCollected.fill(false);
    errandActive = false;
    guardActive = false;
}

void FirstLevel::Enter(World& world)
{
    humanInteractionTarget.clear();
    SyncWelcome(world);
    world.giraffe.Cancel();
    world.neckAction.Reset();
    world.player = world.camera = {};
    world.paused = world.journal = world.moving = world.running = false;
    world.movementPhase = world.time = world.elapsed = world.yaw = 0;
    world.idleTime = 0;
    world.dialogue.clear();
    world.speaker.clear();
    ++world.sceneRevision;
    seat = {};
    attackVisual = hurtVisual = deathTimer = pickupVisual = consumeVisual = 0;
    questCompleteSoundPending = false;
    itemMadeSoundPending = false;
    foodEatSoundPending = false;
    happyVisual = 0;
    surpriseVisual = 0;
    invulnerability = 2.f;
    stats.health = stats.MaxHealth();
    stats.ResetTemperature();
    stats.survival.Reset();
    residents = world.residents;
    animals.resize(residents.size());
    speakingResident = -1;
    dialogueResident = -1;
    dialogueVisitor.clear();
    conversationGestureRemaining = 0.f;
    giftExchange = {};
    std::vector<Vec3> homes;
    const bool campsiteOnly = Terrain() == WorldTerrain::CampsiteOnly;
    for (int i = 0; i < CellCount; ++i)
    {
        Vec3 p = CellCenter(i);
        const float distance = Distance(p, {});
        if (CanWalk(p) && distance >= (campsiteOnly ? 28.f : 8.f) &&
            distance <= (campsiteOnly ? 48.f : legacyStartLayout ? 20.f : 32.f))
            homes.push_back(p);
    }
    std::array<unsigned, 6> appearanceOrdinals{};
    for (size_t i = 0; i < residents.size(); ++i)
    {
        residents[i].home = homes.empty() ? Vec3{0, 0, 4} : homes[i % homes.size()];
        if (legacyStartLayout && i == 0)
            residents[i].home = {0, 0, 4};
        if (legacyStartLayout && i > 0 && !homes.empty())
            residents[i].home = homes[(i - 1) % homes.size()];
        residents[i].position = residents[i].home;
        residents[i].wander = i > 1;
        auto& animal = animals[i];
        animal.wanderSeed = seed ^ (static_cast<std::uint32_t>(i + 1) * 2654435761u);
        animal.hasWanderGoal = animal.walking = false;
        animal.running = false;
        animal.walkPhase = 0.f;
        animal.schedule = ResidentSchedule::Uninitialized;
        animal.returnRoute.clear();
        animal.returnHouse = -1;
        animal.shelter = ResidentShelter::None;
        animal.shelterRoute.clear();
        animal.atShelter = false;
        animal.shelterRetry = 0.f;
        animal.stormReturnRetry = 0.f;
        animal.furnitureVisit = 0;
        animal.furniturePause = 0.f;
        animal.furnitureCooldown = 0.f;
        animal.wanderWait = .12f * static_cast<float>(i);
        animal.species = static_cast<AnimalSpecies>(residents[i].species);
        Biome residentBiome{};
        if (animal.PreferredBiome(residentBiome))
        {
            residents[i].wander = true;
        }
        animal.house = -1;
        animal.hasHabitat = true;
        if (campsiteOnly)
        {
            if (animal.species == AnimalSpecies::Fox)
            {
                animal.species = AnimalSpecies::Meerkat;
                residents[i].species = static_cast<int>(animal.species);
            }
            animal.hasHabitat = false;
            residents[i].wander = false;
        }
        const auto speciesIndex = static_cast<unsigned>(animal.species);
        animal.appearance = ResidentAppearance::Variant(animal.species,
                                                         seed + appearanceOrdinals[speciesIndex]++);
        for (size_t house = 0; house < houses.size(); ++house)
        {
            // Reserve the last house for the giraffe; never mix species in that home.
            if ((animal.species == AnimalSpecies::Giraffe && house + 1 == houses.size()) ||
                (animal.species != AnimalSpecies::Giraffe && house + 1 < houses.size() &&
                 house % 4 == static_cast<size_t>(animal.species)))
            {
                animal.house = static_cast<int>(house);
                const auto closest = std::min_element(homes.begin(),
                                                      homes.end(),
                                                      [&](Vec3 a, Vec3 b)
                                                      {
                                                          return Distance(a, houses[house].position) <
                                                                 Distance(b, houses[house].position);
                                                      });
                if ((!legacyStartLayout || i != 0) && closest != homes.end())
                {
                    residents[i].home = *closest;
                    residents[i].position = *closest;
                }
                break;
            }
        }
    }

    if (campsiteOnly)
    {
        constexpr float otherSpeciesSpacing = 4.f * CellSize;
        constexpr float sameSpeciesSpacing = 10.f * CellSize;
        std::vector<size_t> placedResidents;
        std::vector<int> candidates(CellCount);
        for (int cell = 0; cell < CellCount; ++cell)
        {
            candidates[cell] = cell;
        }
        std::mt19937 spawnRandom(seed);
        std::shuffle(candidates.begin(), candidates.end(), spawnRandom);

        // Give each habitat a resident before placing additional residents.
        for (int pass = 0; pass < 2; ++pass)
        {
            for (size_t i = 0; i < animals.size(); ++i)
            {
                auto& animal = animals[i];
                Biome biome{};
                if (animal.hasHabitat || !animal.PreferredBiome(biome))
                {
                    continue;
                }
                if (pass == 0 && std::any_of(animals.begin(), animals.begin() + i, [&](const AnimalNPC& other)
                    { return other.hasHabitat && other.species == animal.species; }))
                {
                    continue;
                }
                for (int cell : candidates)
                {
                    const Vec3 point = CellCenter(cell);
                    if (cells[cell] != 0 || groundBiomes[cell] != biome || Distance(point, {}) < 12.f ||
                        !CanWalk(point))
                    {
                        continue;
                    }
                    const bool tooClose = std::any_of(placedResidents.begin(), placedResidents.end(),
                        [&](size_t other)
                        {
                            const float spacing = animals[other].species == animal.species
                                                      ? sameSpeciesSpacing : otherSpeciesSpacing;
                            return Distance(point, residents[other].home) < spacing;
                        });
                    if (tooClose)
                    {
                        continue;
                    }
                    placedResidents.push_back(i);
                    residents[i].home = point;
                    residents[i].position = point;
                    residents[i].wander = true;
                    animal.hasHabitat = true;
                    break;
                }
            }
        }
        notice.clear();
        noticeTimer = 0;
        return;
    }
    Notify(intro.Active() ? "박박사: 첫 하루를 시작하자. R로 안내를 확인해."
                          : "시작 튜토리얼 완료 — 자유롭게 생활하거나 피프의 선택 의뢰를 받아 보세요.");
}

bool FirstLevel::CanPlaceFacility(Vec3 position, Vec3 player, bool restoring,
                                  ResourceItem decoration, int quarterTurns, std::uint64_t ignoredFacility) const
{
    return CheckFacilityPlacement(position, player, restoring, decoration, quarterTurns, ignoredFacility) ==
           PlacementFailure::None;
}

PlacementFailure FirstLevel::CheckFacilityPlacement(Vec3 position, Vec3 player, bool restoring,
                                                     ResourceItem decoration, int quarterTurns,
                                                     std::uint64_t ignoredFacility) const
{
    CpuScope scope(CpuMetric::HomeBase);
    if (!restoring && decoration == ResourceItem::GardenKit &&
        std::count_if(home.facilities.begin(), home.facilities.end(),
                      [](const HomeFacility& facility)
                      {
                          return facility.kind == FacilityKind::Garden;
                      }) >= 2)
    {
        return PlacementFailure::GardenCapacity;
    }
    if (!std::isfinite(position.x) || !std::isfinite(position.z) || std::abs(position.x) > 1000000 ||
        std::abs(position.z) > 1000000)
    {
        return PlacementFailure::InvalidGround;
    }
    const bool floor = IsFloorDecor(decoration);
    const auto furniture = FurnitureSize(decoration);
    const Vec3 footprint = furniture.HalfSize(quarterTurns);
    if (IsBaseDecor(decoration) && !InBaseCamp(position))
    {
        return PlacementFailure::OutsideBase;
    }
    const int cell = CellIndex(position);
    const bool outside = InfiniteWorldManager::OutsideVillageMap(position);
    if ((!outside && (cell < 0 || cells[cell] != 0)) || position.y != 0)
    {
        return cell >= 0 && cells[cell] == 2 ? PlacementFailure::Lake : PlacementFailure::InvalidGround;
    }
    if (!ignoredFacility && home.facilities.size() >= HomeBase::MaximumFacilities)
    {
        return PlacementFailure::Capacity;
    }
    if (!IsBaseDecor(decoration) &&
        std::count_if(home.facilities.begin(), home.facilities.end(),
                      [](const HomeFacility& facility)
                      {
                          return facility.kind != FacilityKind::Decoration;
                      }) >= HomeBase::MaximumUtilityFacilities)
    {
        return PlacementFailure::UtilityCapacity;
    }
    if (!restoring && !intro.survivalMode && intro.Active())
    {
        return PlacementFailure::Tutorial;
    }
    if (!restoring && Distance(position, player) < 1.5f)
    {
        return PlacementFailure::Player;
    }
    const auto overlapsFootprint = [&](Vec3 point, float clearance)
    {
        const Vec3 delta = point - position;
        return !restoring && furniture.scale != 1.f &&
               std::abs(delta.x) < footprint.x + clearance &&
               std::abs(delta.z) < footprint.z + clearance;
    };
    if (overlapsFootprint(player, .30f))
    {
        return PlacementFailure::Player;
    }
    for (const auto& resource : resources)
    {
        if ((!resource.Depleted() || resource.KeepsTree()) &&
            (Distance(position, resource.position) < 2.f || overlapsFootprint(resource.position, .65f)))
        {
            return PlacementFailure::Resource;
        }
    }
    for (size_t i = 0; errandActive && i < herbSites.size(); ++i)
    {
        if (!herbsCollected[i] && Distance(position, herbSites[i]) < 2.f)
        {
            return PlacementFailure::Resource;
        }
    }
    if (welcomeActive && ((!welcomeResin && Distance(position, welcomeResinPosition) < 2.f) ||
                          (!welcomeStone && Distance(position, welcomeStonePosition) < 2.f)))
    {
        return PlacementFailure::Resource;
    }
    for (const auto& facility : home.facilities)
    {
        if ((ignoredFacility && facility.id == ignoredFacility) || floor != IsFloorDecor(facility.decoration))
        {
            continue;
        }
        const auto installed = FurnitureSize(facility.decoration);
        if (!restoring && !floor && (furniture.scale != 1.f || installed.scale != 1.f))
        {
            const auto halfSize = [](ResourceItem item, int rotation)
            {
                const auto dims = FurnitureSize(item);
                if (dims.scale != 1.f)
                {
                    return dims.HalfSize(rotation);
                }
                if (IsFenceDecor(item))
                {
                    return rotation % 2 ? Vec3{.34f, 0.f, 1.10f} : Vec3{1.10f, 0.f, .34f};
                }
                return Vec3{1.20f, 0.f, 1.20f};
            };
            const Vec3 clearance = halfSize(decoration, quarterTurns) +
                                   halfSize(facility.decoration, facility.quarterTurns) + Vec3{.10f, 0.f, .10f};
            const Vec3 delta = position - facility.position;
            if (std::abs(delta.x) < clearance.x && std::abs(delta.z) < clearance.z)
            {
                return PlacementFailure::Facility;
            }
            continue;
        }
        const bool nearDiningChair = (decoration == ResourceItem::WoodenChair ||
                                      facility.decoration == ResourceItem::WoodenChair) &&
                                     IsDiningFurniture(decoration) && IsDiningFurniture(facility.decoration);
        const bool nearTeaTable = (decoration == ResourceItem::TeaTable ||
                                   facility.decoration == ResourceItem::TeaTable) &&
                                  IsLoungeFurniture(decoration) && IsLoungeFurniture(facility.decoration);
        if (nearDiningChair || nearTeaTable)
        {
            const auto footprint = [&](ResourceItem item, int rotation)
            {
                if (nearDiningChair)
                {
                    return DiningFurnitureHalfSize(item, rotation);
                }
                const Vec3 size = LoungeFurnitureHalfSize(item);
                return rotation % 2 ? Vec3{size.z, 0, size.x} : size;
            };
            const Vec3 clearance = footprint(decoration, quarterTurns) +
                                   footprint(facility.decoration, facility.quarterTurns) +
                                   Vec3{.10f, 0, .10f};
            const Vec3 delta = position - facility.position;
            if (std::abs(delta.x) < clearance.x && std::abs(delta.z) < clearance.z)
            {
                return PlacementFailure::Facility;
            }
            continue;
        }
        const bool adjacent = floor || (IsFenceDecor(decoration) && IsFenceDecor(facility.decoration));
        if (Distance(position, facility.position) < (adjacent ? 1.95f : 2.2f))
        {
            return PlacementFailure::Facility;
        }
    }
    if (InBaseCamp(position) && !restoring)
    {
        for (size_t index = 0; index < residents.size(); ++index)
        {
            if (animals[index].visitingBase && Distance(position, residents[index].position) < 1.6f)
            {
                return PlacementFailure::Resident;
            }
        }
    }
    // Check the footprint against blocked ground tiles, including along the map edge.
    const float checkX = !restoring ? std::max(1.1f, footprint.x) : 1.1f;
    const float checkZ = !restoring ? std::max(1.1f, footprint.z) : 1.1f;
    for (float z : {-checkZ, 0.f, checkZ})
    {
        for (float x : {-checkX, 0.f, checkX})
        {
            const int occupied = CellIndex(position + Vec3{x, 0, z});
            if (occupied >= 0 && cells[occupied] != 0)
            {
                return cells[occupied] == 2 ? PlacementFailure::Lake : PlacementFailure::InvalidGround;
            }
        }
    }
    if (baseCampEnabled)
    {
        if (Distance(position, TravelHatch(position)) < 3.6f ||
            Distance(position, InBaseCamp(position) ? BaseCampCenter() : Vec3{}) < 2.1f)
        {
            return PlacementFailure::Portal;
        }
        const Vec3 offset = position - BaseCampCenter();
        if (std::abs(offset.x) <= CurrentBaseCampHalfSize() + 8.f && std::abs(offset.z) <= CurrentBaseCampHalfSize() + 8.f)
        {
            const bool fits = std::abs(offset.x) <= CurrentBaseCampHalfSize() - std::max(1.5f, checkX) &&
                              std::abs(offset.z) <= CurrentBaseCampHalfSize() - std::max(1.5f, checkZ);
            return fits ? PlacementFailure::None : PlacementFailure::OutsideBase;
        }
    }
    return infiniteWorld.CheckFacilityPlacement(position, restoring);
}

const char* FirstLevel::PlacementFailureText(PlacementFailure failure)
{
    switch (failure)
    {
    case PlacementFailure::OutsideBase: return "거점 경계 안쪽에 놓으세요.";
    case PlacementFailure::Lake: return "호수 또는 물가와 겹칩니다.";
    case PlacementFailure::Resource: return "채집물과 겹칩니다.";
    case PlacementFailure::Facility: return "이미 설치한 시설이나 장식과 겹칩니다.";
    case PlacementFailure::Player: return "플레이어와 너무 가깝습니다.";
    case PlacementFailure::Resident: return "주민과 너무 가깝습니다.";
    case PlacementFailure::Portal: return "바닥 문이나 지역 입구와 너무 가깝습니다.";
    case PlacementFailure::Capacity: return "전체 설치 한도에 도달했습니다.";
    case PlacementFailure::UtilityCapacity: return "시설 설치 한도에 도달했습니다.";
    case PlacementFailure::GardenCapacity: return "텃밭은 최대 2개까지 설치할 수 있습니다.";
    case PlacementFailure::Tutorial: return "현재 튜토리얼 단계에서는 설치할 수 없습니다.";
    case PlacementFailure::Unloaded: return "아직 로드되지 않은 지역입니다.";
    case PlacementFailure::ItemUnavailable: return "설치할 물품을 가방에서 다시 선택하세요.";
    case PlacementFailure::InvalidGround: return "건물이나 장애물이 없는 평평한 땅을 선택하세요.";
    case PlacementFailure::None: return "";
    }
    return "";
}

void FirstLevel::ReportPlacementFailure(ResourceItem item, Vec3 position, PlacementFailure failure, bool moving)
{
    const std::string action = moving ? "이동 실패" : "설치 실패";
    const char* reason = PlacementFailureText(failure);
    Notify(action + " · " + reason);

    std::ostringstream detail;
    detail << std::fixed << std::setprecision(1) << "X " << position.x << " / Z " << position.z << " · " << reason;
    const char* name = item == ResourceItem::Count ? "선택한 물품" : HarvestableObject::Name(item);
    RecordMonitorEvent("placement-event", action + " · " + name, detail.str());
}

bool FirstLevel::PlaceFacility(World& world, Vec3 position)
{
    const ResourceItem kit = pendingPlacement;
    const auto failure = !IsFacilityKit(kit) || inventory.Selected() != kit
                             ? PlacementFailure::ItemUnavailable
                             : CheckFacilityPlacement(position, world.player, false, kit, placementQuarterTurns);
    if (failure != PlacementFailure::None)
    {
        ReportPlacementFailure(kit, position, failure, false);
        return false;
    }
    Inventory next = inventory;
    if (!next.RemoveSelected())
    {
        ReportPlacementFailure(kit, position, PlacementFailure::ItemUnavailable, false);
        return false;
    }
    HomeFacility facility;
    facility.id = home.nextId;
    facility.decoration = IsBaseDecor(kit) ? kit : ResourceItem::Count;
    facility.kind = IsBaseDecor(kit) ? FacilityKind::Decoration
                    : kit == ResourceItem::StorageKit      ? FacilityKind::Storage
                    : kit == ResourceItem::CampfireKit   ? FacilityKind::Campfire
                    : kit == ResourceItem::DryingRackKit ? FacilityKind::DryingRack
                    : kit == ResourceItem::GardenKit     ? FacilityKind::Garden
                                                         : FacilityKind::Cooking;
    facility.position = position;
    facility.quarterTurns = IsRotatableDecor(kit) ? placementQuarterTurns : 0;
    facility.fuelSeconds = facility.kind == FacilityKind::Campfire ? 60 : 0;
    facility.storage.SetFreshnessContext(world.elapsed,
                                         TimeWeatherManager::Instance().Settings().secondsPerDay,
                                         facility.HasStorage());
    home.facilities.push_back(facility);
    inventory = next;
    ++home.nextId;
    if (!IsBaseDecor(kit) || inventory.Selected() != kit)
    {
        pendingPlacement = ResourceItem::Count;
        placementQuarterTurns = 0;
    }
    placementValid = false;
    world.giraffe.Cancel();
    world.neckAction.Reset();
    harvestSoundPosition = position;
    pendingHarvestSound = IsFloorDecor(kit) ? HarvestSound::TilePlace : HarvestSound::FurniturePlace;
    Notify(IsBaseDecor(kit) ? "꾸미기 물품을 설치했습니다." : "설치 완료 · 가까이 다가가 R로 사용하세요.");
    return true;
}

bool FirstLevel::EatSelectedFood()
{
    const auto item = inventory.Selected();
    const float freshness = inventory.Freshness(inventory.SelectedIndex());
    const auto nutrition = ItemNutrition(item, freshness);
    if (nutrition.fullness <= 0)
    {
        return false;
    }
    CpuScope scope(CpuMetric::Interaction);
    const ResourceItem meal = baseTutorial.fruitChoice == 1 ? ResourceItem::RoastedBanana
                                                           : ResourceItem::RoastedCoconut;
    const bool tutorialMeal = baseTutorial.stage == BaseTutorialStage::Meal && baseTutorial.roasted &&
                              !baseTutorial.ate && item == meal;
    if (!tutorialMeal && stats.health >= stats.MaxHealth() && stats.survival.Fullness() >= 100)
    {
        Notify("체력과 포만감이 가득 차 있습니다. 음식은 소모하지 않습니다.");
        return true;
    }
    if (!inventory.RemoveSelected())
    {
        return true;
    }
    consumedItem = item;
    consumeVisual = ConsumeSeconds;
    foodEatSoundPending = item != ResourceItem::NightFlowerTea && item != ResourceItem::HoneyNightFlowerTea;
    pickupVisual = 0;
    const int recovery = nutrition.health + (stats.HasAnimalTrait(0) ? 4 : 0);
    stats.health = std::min(stats.MaxHealth(), stats.health + recovery);
    stats.survival.Feed(nutrition.fullness);
    if (tutorialMeal)
    {
        baseTutorial.ate = true;
    }
    Notify(std::string(HarvestableObject::Name(item)) +
           (freshness <= 0      ? " 섭취 / 오래된 음식 · 기본 회복 효과 50%"
            : freshness <= .25f ? " 섭취 / 오래된 음식 · 기본 회복 효과 75%"
                                : " 섭취 / 체력·포만감 회복"));
    return true;
}

bool FirstLevel::NearCookingHeat(Vec3 position) const
{
    if (NearFacility(position, FacilityKind::Cooking))
    {
        return true;
    }
    for (const auto& facility : home.facilities)
    {
        const float distance = Distance(position, facility.position);
        const Actor* actor = collisionScene ? collisionScene->Find(facility.ActorName(seed)) : nullptr;
        if (facility.kind != FacilityKind::Campfire || facility.fuelSeconds < 2 || distance < .01f ||
            distance > 3.2f || (collisionScene && (!actor || !collisionScene->IsActive(actor->Id()))))
        {
            continue;
        }
        const Vec3 approach = facility.position + (position - facility.position) * (1.6f / distance);
        if (ClearSegment(position, approach))
        {
            return true;
        }
    }
    return false;
}

bool FirstLevel::NearInstalledPot(Vec3 position) const
{
    for (const auto& facility : home.facilities)
    {
        const float distance = Distance(position, facility.position);
        const Actor* actor = collisionScene ? collisionScene->Find(facility.ActorName(seed)) : nullptr;
        if (facility.kind != FacilityKind::Campfire || !facility.clayPot || facility.fuelSeconds < 2 ||
            distance < .01f || distance > 3.2f ||
            (collisionScene && (!actor || !collisionScene->IsActive(actor->Id()))))
        {
            continue;
        }
        const Vec3 approach = facility.position + (position - facility.position) * (1.6f / distance);
        if (ClearSegment(position, approach))
        {
            return true;
        }
    }
    return false;
}

bool FirstLevel::NearFacility(Vec3 position, FacilityKind kind) const
{
    for (const auto& facility : home.facilities)
    {
        const float distance = Distance(position, facility.position);
        const Actor* actor = collisionScene ? collisionScene->Find(facility.ActorName(seed)) : nullptr;
        if (facility.kind != kind || distance > 3.2f || distance < .01f ||
            (collisionScene && (!actor || !collisionScene->IsActive(actor->Id()))))
        {
            continue;
        }
        const Vec3 approach = facility.position + (position - facility.position) * (1.6f / distance);
        if (ClearSegment(position, approach))
        {
            return true;
        }
    }
    return false;
}

const HomeFacility* FirstLevel::FindInteractionFacility(const World& world, bool displayOnly, bool moving) const
{
    if (intro.Active())
    {
        return nullptr;
    }
    const HomeFacility* nearest = nullptr;
    float nearestDistance = 3.2f;
    for (const auto& facility : home.facilities)
    {
        const float distance = Distance(world.player, facility.position);
        const bool gate = facility.decoration == ResourceItem::WoodenGate;
        const bool display = facility.DisplayCapacity() > 0;
        const bool seatTarget = IsSeat(facility.decoration);
        if (moving && (!IsBaseDecor(facility.decoration) || IsFloorDecor(facility.decoration) ||
                       IsFenceDecor(facility.decoration) || !InBaseCamp(facility.position)))
        {
            continue;
        }
        if (seatTarget && !moving)
        {
            Transform facing;
            facing.yaw = DecorYaw(facility.quarterTurns);
            const Vec3 forward = SceneMatrix::FromTransform(facing).Normal({0, 0, 1});
            const Vec3 delta = world.player - facility.position;
            if (distance > 1.65f * FurnitureSize(facility.decoration).scale ||
                delta.x * forward.x + delta.z * forward.z < .32f)
            {
                continue;
            }
        }
        if (!moving && displayOnly != display)
        {
            continue;
        }
        const Vec3 delta = world.player - facility.position;
        const float approachDistance = FacilityApproachDistance(facility, delta, distance);
        const Vec3 approach = (gate || seatTarget || FurnitureSize(facility.decoration).scale != 1.f) &&
                                      distance <= approachDistance
                                  ? world.player
                                  : facility.position + delta * (approachDistance / std::max(.01f, distance));
        if ((!moving && facility.kind == FacilityKind::Decoration && !gate && !display && !seatTarget && !facility.HasStorage() &&
             facility.decoration != ResourceItem::FlowerPot) ||
            distance > nearestDistance ||
            !world.ActorActive(facility.ActorName(seed)) ||
            !ClearSegment(world.player, approach))
        {
            continue;
        }
        nearest = &facility;
        nearestDistance = distance;
    }
    return nearest;
}

bool FirstLevel::Sit(World& world, const HomeFacility& facility)
{
    if (seat.facility || stats.health <= 0 || world.neckAction.Busy())
    {
        return true;
    }

    Transform chair;
    chair.position = facility.position;
    chair.yaw = DecorYaw(facility.quarterTurns);
    const Vec3 side = SceneMatrix::FromTransform(chair).Normal({1, 0, 0});
    const Vec3 delta = world.player - facility.position;
    const float lateral = side.x * delta.x + side.z * delta.z;
    const auto furniture = FurnitureSize(facility.decoration);
    seat.facility = facility.id;
    const float cushion = facility.decoration == ResourceItem::DoubleSofa
                              ? (lateral < 0.f ? -.35f : .35f) : 0.f;
    seat.offset = Vec3{cushion, 0.f, .02f} * furniture.scale;
    seat.height = furniture.SeatHeight();
    world.yaw = chair.yaw;
    world.giraffe.Cancel();
    pickupVisual = consumeVisual = 0.f;
    return true;
}

void FirstLevel::UpdateSeating(World& world, Input& input, float dt)
{
    if (!seat.facility)
    {
        return;
    }
    const auto* chair = home.Find(seat.facility);
    if (!chair || !world.ActorActive(chair->ActorName(seed)) || stats.health <= 0 || hurtVisual > 0.f)
    {
        seat = {};
        return;
    }

    if (input.pressed['r'] || input.down['w'] || input.down['a'] ||
        input.down['s'] || input.down['d'] || input.moveClicked)
    {
        seat.rising = true;
    }
    input.pressed['r'] = false;
    input.moveClicked = false;
    if (seat.rising)
    {
        seat.blend = std::max(0.f, seat.blend - dt / .38f);
        if (seat.blend == 0.f)
        {
            seat = {};
            return;
        }
    }
    else
    {
        seat.blend = std::min(1.f, seat.blend + dt / .46f);
    }

    if (chair->decoration == ResourceItem::RockingChair && seat.blend >= .95f && !seat.rising)
    {
        seat.rockTime = std::fmod(seat.rockTime + dt, 2.41661f);
    }
}

bool FirstLevel::InteractFacility(World& world, bool displayOnly)
{
    const auto* target = FindInteractionFacility(world, displayOnly);
    auto* nearest = target ? home.Find(target->id) : nullptr;
    if (nearest)
    {
        auto& facility = *nearest;
        if (displayOnly && RecoverLoot(world))
        {
            return true;
        }
        craftingOpen = false;
        world.journal = false;
        pendingPlacement = ResourceItem::Count;
        if (IsSeat(facility.decoration))
        {
            return Sit(world, facility);
        }
        if (facility.DisplayCapacity() > 0)
        {
            const bool teaTable = facility.decoration == ResourceItem::TeaTable;
            const auto selected = inventory.Selected();
            if (selected == ResourceItem::Count)
            {
                for (int slot = facility.DisplayCapacity() - 1; slot >= 0; --slot)
                {
                    if (facility.storage.At(slot).count > 0)
                    {
                        Notify(facility.storage.TransferSlotTo(slot, inventory)
                                   ? "진열품을 회수했습니다."
                                   : "가방에 공간이 부족해 진열품을 회수할 수 없습니다.");
                        return true;
                    }
                }
                Notify(teaTable ? "차 또는 과일을 선택하고 R를 누르세요."
                                : "진열할 아이템을 선택하고 R를 누르세요.");
            }
            else if (IsFacilityKit(selected) || !facility.AcceptsDisplayItem(selected))
            {
                Notify(teaTable ? "티테이블에는 밤꽃차와 바나나, 코코넛을 올려둘 수 있습니다."
                                : "설치용 물품은 선반에 진열할 수 없습니다.");
            }
            else
            {
                for (int slot = 0; slot < facility.DisplayCapacity(); ++slot)
                {
                    if (inventory.DisplaySelectedOne(facility.storage, slot))
                    {
                        Notify(teaTable ? "티테이블에 아이템을 올려두었습니다." : "선반에 아이템 1개를 진열했습니다.");
                        return true;
                    }
                }
                Notify(teaTable ? "티테이블의 아이템을 먼저 회수하세요." : "진열할 수 있는 빈 칸이 없습니다.");
            }
        }
        else if (facility.decoration == ResourceItem::WoodenGate)
        {
            openStorage = 0;
            if (GateBlocks(facility, world.player, !facility.gateOpen))
            {
                Notify("문이 움직이는 자리를 비워 주세요.");
            }
            else
            {
                facility.gateOpen = !facility.gateOpen;
                Notify(facility.gateOpen ? "울타리 문을 열었습니다." : "울타리 문을 닫았습니다.");
            }
        }
        else if (facility.decoration == ResourceItem::FlowerPot)
        {
            openStorage = 0;
            const auto selected = inventory.Selected();
            if (IsPottedFlower(selected))
            {
                Notify(facility.PlantFlower(inventory) ? "화분에 꽃을 심었습니다."
                                                      : "이미 꽃이 있습니다. 빈손으로 R를 눌러 회수하세요.");
            }
            else if (selected == ResourceItem::Count && facility.flower != ResourceItem::Count)
            {
                Notify(facility.TakeFlower(inventory) ? "화분에서 꽃을 회수했습니다."
                                                     : "가방에 빈 칸이 필요합니다. 꽃은 화분에 남습니다.");
            }
            else
            {
                Notify(facility.flower == ResourceItem::Count ? "꽃을 선택한 뒤 R를 눌러 심으세요."
                                                            : "빈손으로 R를 눌러 꽃을 회수하세요.");
            }
        }
        else if (facility.kind == FacilityKind::Campfire)
        {
            openStorage = 0;
            if (inventory.Selected() == ResourceItem::ClayPot)
            {
                Notify(facility.PlacePot(inventory)
                           ? "냄비를 모닥불에 올렸습니다. 불을 켜고 제작창에서 수프를 조리하세요."
                           : "이미 냄비가 올라가 있습니다. 빈손 상태에서 R로 회수하세요.");
                world.neckAction.Reset();
                return true;
            }
            if (facility.clayPot && inventory.Selected() == ResourceItem::Count)
            {
                Notify(facility.TakePot(inventory) ? "점토 냄비를 회수했습니다."
                                                   : "가방 공간이 부족합니다. 냄비는 모닥불에 유지됩니다.");
                world.neckAction.Reset();
                return true;
            }
            if (inventory.Selected() == ResourceItem::Banana || inventory.Selected() == ResourceItem::Coconut)
            {
                const ResourceItem fruit = inventory.Selected();
                const bool roasted = facility.Roast(inventory);
                if (roasted && baseTutorial.stage == BaseTutorialStage::Meal &&
                    baseTutorial.wood && baseTutorial.stone && InBaseCamp(facility.position) &&
                    fruit == (baseTutorial.fruitChoice == 1 ? ResourceItem::Banana : ResourceItem::Coconut))
                {
                    baseTutorial.roasted = true;
                }
                if (roasted)
                {
                    happyVisual = .9f;
                }
                Notify(
                    roasted
                        ? "굽기 완료 · 재료 1개 / 연료 2초 사용 · 가방에서 선택해 먹으세요."
                        : "굽기 실패 · 연료 2초와 가방 공간이 필요합니다. 목재를 선택하고 R로 보충하세요.");
                world.neckAction.Reset();
                return true;
            }
            const bool added = facility.Refuel(inventory);
            Notify(std::string(added ? "목재 1개 보충 · " : "목재 필요 또는 연료 여유 부족 · ") +
                   "모닥불 연료 " + std::to_string(int(std::ceil(facility.fuelSeconds))) + "/240초");
        }
        else if (facility.kind == FacilityKind::DryingRack)
        {
            openStorage = 0;
            const bool wasDrying = facility.crop != ResourceItem::Count;
            const bool done = facility.Dry(inventory,
                                           world.elapsed,
                                           TimeWeatherManager::Instance().Settings().secondsPerDay);
            if (done)
            {
                Notify(wasDrying ? "건조 식량 회수 · 6일 보관 / 가방 별도 1칸 필요"
                                 : "건조 시작 · 반나절 뒤 R로 회수하세요.");
            }
            else
            {
                Notify(wasDrying
                           ? "건조 중 또는 가방 공간 부족 · 남은 시간 " +
                                 std::to_string(int(std::max(0., facility.readyAt - world.elapsed))) + "초"
                           : "신선한 바나나·버섯·미역을 선택하고 R로 건조하세요.");
            }
        }
        else if (facility.kind == FacilityKind::Garden)
        {
            openStorage = 0;
            const Season season = TimeWeatherManager::Instance().State().season;
            if (facility.Ready(world.elapsed))
            {
                const ResourceItem crop = facility.crop;
                const int amount = facility.HarvestCount(season);
                const bool seasonal = HomeFacility::SeasonalCrop(season) == crop;
                const bool harvested = facility.Harvest(inventory, world.elapsed, season);
                if (harvested)
                {
                    harvestSoundPosition = facility.position;
                    pendingHarvestSound = HarvestSound::Gather;
                    happyVisual = .9f;
                }
                Notify(harvested
                           ? std::string(HarvestableObject::Name(crop)) + " " + std::to_string(amount) +
                                 "개 수확" + (seasonal ? " (제철 +1 포함)" : "") + " · 다시 심을 수 있습니다."
                           : "가방 공간이 부족합니다. 작물은 텃밭에 그대로 남아 있습니다.");
            }
            else if (facility.crop != ResourceItem::Count)
            {
                Notify(std::string(HarvestableObject::Name(facility.crop)) + " 성장 중 · 수확까지 약 " +
                       std::to_string(int(std::ceil(facility.readyAt - world.elapsed))) +
                       "초 · 현재 계절 기준 " + std::to_string(facility.HarvestCount(season)) + "개");
            }
            else if (facility.Plant(inventory,
                                    world.elapsed,
                                    TimeWeatherManager::Instance().Settings().secondsPerDay))
            {
                Notify("심기 완료 · 바나나 2일/코코넛 3일 성장 · 여름 바나나·가을 코코넛 수확 +1");
            }
            else
            {
                Notify("빈 텃밭 · G를 누른 채 숫자키로 바나나/코코넛 선택 → G를 놓고 R로 1개 심기");
            }
        }
        else if (facility.HasStorage())
        {
            openStorage = openStorage == facility.id ? 0 : facility.id;
            Notify(std::string(facility.decoration == ResourceItem::LowCabinet ? "낮은 수납장" : "보관함") +
                   " · 아이템 클릭으로 묶음 이동 / 음식 신선도 감소 속도 1/2");
        }
        else
        {
            openStorage = 0;
            craftingOpen = craftingCatalog = true;
            craftingCategory = static_cast<int>(RecipeCategory::Food);
            selectedRecipe = 10;
            Notify("조리대 · 음식 분류에서 재료를 확인하고 만드세요.");
        }
        world.neckAction.Reset();
        return true;
    }
    return false;
}

int FirstLevel::CookingResidentIndex() const
{
    for (size_t i = 0; i < residents.size(); ++i)
    {
        if (std::string(residents[i].name).find("소담") == 0)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

bool FirstLevel::InteractCookingErrand(World& world)
{
    const int issuer = CookingResidentIndex();
    if (intro.Active() || (welcomeActive && !welcomeComplete) || issuer < 0 ||
        issuer >= int(animals.size()) || !world.ActorActive("resident/" + std::to_string(issuer)) ||
        Distance(world.player, residents[issuer].position) >= 2.5f ||
        !ClearSegment(world.player, residents[issuer].position))
    {
        return false;
    }
    world.residentGreetingPending = cookingConfirmation == 0;
    if (cookingErrand.Completed())
    {
        Notify("소담: 고마워! 배운 나들이 과일쌈을 챙겨 다음 산책을 준비해 봐.");
    }
    else if (cookingErrand.stage == CookingErrandStage::Available)
    {
        if (cookingConfirmation == 1 && cookingErrand.Accept(issuer))
        {
            cookingConfirmation = 0;
            Notify("소담의 부탁 수락 · 조리대에서 따뜻한 한 끼 1개를 만들어 가져다주세요.");
        }
        else
        {
            cookingConfirmation = 1;
            Notify("소담: 따뜻한 한 끼 1개를 부탁할게. R 다시 눌러 수락 / ESC 취소");
        }
    }
    else if (inventory.Count(ResourceItem::WarmMeal) == 0)
    {
        cookingConfirmation = 0;
        Notify(
            "소담: 미역 2·바나나 1·코코넛 1을 모아 조리대에서 만들어 줘. 음식은 선택하지 않고 가져와도 돼.");
    }
    else if (cookingConfirmation != 2)
    {
        cookingConfirmation = 2;
        Notify("소담에게 따뜻한 한 끼 1개 전달? R로 확정 / ESC 취소 · 과일쌈 제작법·친밀도·금화 보상");
    }
    else if (cookingErrand.Deliver(issuer, inventory))
    {
        questCompleteSoundPending = true;
        cookingConfirmation = 0;
        stats.gold = std::min(1000000, stats.gold + CookingErrand::GoldReward);
        auto& animal = animals[issuer];
        const int before = animal.affection;
        animal.affection = std::min(100, animal.affection + CookingErrand::AffectionReward);
        ReactToAffectionGain(issuer, animal.affection - before);
        if (animal.affection == 100)
        {
            stats.UnlockAnimalTrait(static_cast<unsigned>(animal.species));
        }
        Notify("소담의 부탁 완료! 과일쌈 제작법 습득 · 친밀도 +15(최대 100) / 금화 +8");
    }
    notice += ConversationReward(world, issuer);
    noticeTimer = 8;
    world.giraffe.Cancel();
    world.neckAction.Reset();
    return true;
}

void FirstLevel::SyncWelcome(World& world) const
{
    world.resin = welcomeResinPosition;
    world.stone = welcomeStonePosition;
    world.lantern = {};
    world.accepted = welcomeActive;
    world.hasResin = welcomeResin;
    world.hasStone = welcomeStone;
    world.repaired = welcomeRepaired;
    world.complete = welcomeComplete;
}

void FirstLevel::StartWelcome(World& world)
{
    if (Terrain() == WorldTerrain::CampsiteOnly)
    {
        return;
    }
    welcomeActive = true;
    welcomeResin = welcomeStone = welcomeRepaired = welcomeComplete = false;
    SyncWelcome(world);
    Notify("피프: 환영등이 꺼졌어! 노란 표식의 수지·햇돌을 모아 브루노에게 가져다줄래?");
    noticeTimer = 12;
}

bool FirstLevel::TryGiftToResident(World& world, int slot, Vec3 cursor)
{
    CpuScope scope(CpuMetric::Interaction);
    int target = -1;
    float front = -std::numeric_limits<float>::max();
    for (size_t i = 0; i < residents.size(); ++i)
    {
        const Actor* actor = world.scene.Find("resident/" + std::to_string(i));
        if (!actor || !world.scene.IsVisible(actor->Id()) || !world.scene.IsActive(actor->Id()))
        {
            continue;
        }
        const Vec3 position = world.scene.WorldPosition(actor->Id());
        const Vec3 offset = cursor - position;
        const float height = -(offset.x + offset.z) * .5f;
        const auto& animal = animals[i];
        const float top = (animal.species == AnimalSpecies::Bear ? 3.7f : 3.3f) * animal.appearance.size;
        if (std::abs(offset.x - offset.z) < 1.2f * animal.appearance.size && height >= -.2f && height <= top &&
            position.x + position.z > front)
        {
            target = static_cast<int>(i);
            front = position.x + position.z;
        }
    }
    if (target < 0)
    {
        return false;
    }
    if (intro.Active() && (intro.stage != 5 || intro.resident != target ||
                           inventory.At(slot).item != ResourceItem::Wood))
    {
        Notify("관계 배우기 단계에서 대화한 주민에게 목재 1개를 드래그하세요.");
        return true;
    }
    if (Distance(world.player, residents[target].position) >= 2.5f ||
        !ClearSegment(world.player, residents[target].position))
    {
        Notify("선물하려면 주민에게 가까이 다가가세요.");
        return true;
    }
    auto& animal = animals[target];
    const auto gift = inventory.At(slot).item;
    int gain = 0;
    bool disliked = false;
    if (!animal.Give(inventory, slot, stats, TimeWeatherManager::Instance().State(), intro.Active(), gain, disliked))
    {
        Notify(animal.affection >= 100 ? "이미 최대 호감도입니다." : "지금은 이 아이템을 선물할 수 없습니다.");
        return true;
    }
    StartGiftExchange(world, target, gift, false);
    RecordMonitorEvent("resident-event", residents[target].name ? residents[target].name : "주민",
                       std::string(HarvestableObject::Name(gift)) + " 선물 · " +
                           (disliked ? "비선호" : "수락") + " · 호감도 " +
                           (gain > 0 ? "+" : "") + std::to_string(gain));
    if (disliked)
    {
        speakingResident = target;
        dislikedGiftReaction = true;
        conversationGestureRemaining = ConversationGestureDuration;
        Notify("선물이 마음에 들지 않는 모양이에요. · 호감도 " + std::to_string(gain) +
               " (" + std::to_string(animal.affection) + "/100)");
        return true;
    }
    ReactToAffectionGain(target, gain);
    if (intro.stage == 5 && intro.resident == target)
    {
        intro.gifted = true;
    }
    Notify("호감도 +" + std::to_string(gain) + " (" + std::to_string(animal.affection) + "/100)" +
           (animal.affection == 100 && animal.species != AnimalSpecies::Owl
                ? std::string(" · 해금: ") + animal.RewardName()
                : ""));
    return true;
}

Vec3 FirstLevel::GuidePosition() const
{
    return residents.empty() ? Vec3{0, 0, 4} : residents.front().position;
}

Vec3 FirstLevel::TutorialGoal(Vec3 from) const
{
    if (intro.stage == 6)
    {
        return intro.humanContact ? Vec3{} : Vec3{64, 0, 0};
    }
    if (!intro.Active() && welcomeActive && !welcomeComplete)
    {
        return !welcomeResin                              ? welcomeResinPosition
               : !welcomeStone                            ? welcomeStonePosition
               : !welcomeRepaired && residents.size() > 1 ? residents[1].position
                                                          : Vec3{};
    }
    Vec3 result = from;
    float nearest = 1000000;
    for (const auto& resource : resources)
    {
        const auto item = resource.Item();
        const bool needed = (intro.stage == 1 && ((item == ResourceItem::Banana && intro.bananas < 2) ||
                                                  (item == ResourceItem::Seaweed && intro.seaweed < 4))) ||
                            (intro.stage == 3 && ((item == ResourceItem::Wood && intro.wood < 4) ||
                                                  (item == ResourceItem::Stone && intro.stone < 2)));
        const float distance = Distance(from, resource.position);
        if (needed && !resource.Depleted() && distance < nearest)
        {
            result = resource.position;
            nearest = distance;
        }
    }
    if (intro.stage == 5)
    {
        for (size_t i = 0; i < residents.size(); ++i)
        {
            const float distance = Distance(from, residents[i].position);
            if (animals[i].Active(TimeWeatherManager::Instance().State()) && distance < nearest)
            {
                result = residents[i].position;
                nearest = distance;
            }
        }
    }
    return result;
}

void FirstLevel::UseScene(const SceneGraph* graph)
{
    collisionScene = graph;
}

bool FirstLevel::GuardCleared() const
{
    return guardActive && !enemies.empty() &&
           std::all_of(enemies.begin(),
                       enemies.end(),
                       [](const LevelEnemy& enemy)
                       {
                           return enemy.health <= 0;
                       });
}

std::string FirstLevel::Objective() const
{
    if (intro.Active())
    {
        return std::string("박박사 [") + std::to_string(intro.stage + 1) + "/" +
               std::to_string(intro.StageCount()) + "] " + intro.Title() +
               (intro.speaking ? " — R로 설명 확인" : " · " + intro.Progress());
    }
    if (welcomeActive && !welcomeComplete)
    {
        if (!welcomeResin || !welcomeStone)
        {
            return std::string("마을의 첫 불빛 · 수지 ") + (welcomeResin ? "완료" : "미획득") + " / 햇돌 " +
                   (welcomeStone ? "완료" : "미획득") + " [대상 클릭]";
        }
        return welcomeRepaired ? "마을의 첫 불빛 · 광장 등불 가까이에서 R로 점등"
                               : "마을의 첫 불빛 · 브루노에게 재료 전달 [R]";
    }
    if (GuardCleared())
        return "피프에게 숲길 의뢰 완료 보고하기 [R]";
    if (errandActive)
    {
        int count = int(std::count(herbsCollected.begin(), herbsCollected.end(), true));
        return count == 3 ? "약초를 모았어요! 피프에게 전달하기 [R]"
                          : "이웃을 위한 약초 모으기 [좌클릭] " + std::to_string(count) + "/3";
    }
    if (guardActive)
        return "선택 의뢰: 북서쪽 숲길의 침입자 두 명 정리";
    if (cookingErrand.stage == CookingErrandStage::Active)
    {
        return inventory.Count(ResourceItem::WarmMeal) > 0
                   ? "소담의 부탁 · 따뜻한 한 끼 1개 전달 [R]"
                   : "소담의 부탁 · 조리대에서 따뜻한 한 끼 1개 만들기";
    }
    if (intro.survivalMode)
    {
        return "자유 생존 · 식량·도구·기후 용품 준비 / 거점 설치 / 탐험";
    }
    if (!cookingErrand.Completed())
    {
        return "자유 생활 · 요리사 소담에게 음식 부탁 듣기 [R] / 피프 반복 의뢰";
    }
    return "시작 튜토리얼 완료 · 자유 생활 / 피프 R 반복 의뢰 / F 선택 숲길 의뢰";
}

std::vector<Vec3> FirstLevel::ResidentRoute(Vec3 from, Vec3 destination) const
{
    if (!CanWalk(destination))
    {
        return {};
    }
    if (ClearSegment(from, destination))
    {
        return {destination};
    }

    const int start = CellIndex(from);
    const int finish = CellIndex(destination);
    if (start < 0 || finish < 0 || !ClearSegment(from, CellCenter(start)) ||
        !ClearSegment(CellCenter(finish), destination))
    {
        return {};
    }

    std::array<int, CellCount> parent;
    parent.fill(-1);
    parent[start] = start;
    std::queue<int> open;
    open.push(start);
    while (!open.empty() && parent[finish] < 0)
    {
        const int cell = open.front();
        open.pop();
        const int x = cell % Side;
        const int z = cell / Side;
        const int neighbors[] = {x > 0 ? cell - 1 : -1, x + 1 < Side ? cell + 1 : -1,
                                 z > 0 ? cell - Side : -1, z + 1 < Side ? cell + Side : -1};
        for (int next : neighbors)
        {
            if (next >= 0 && parent[next] < 0 && cells[next] != 2 && cells[next] != 3 &&
                ClearSegment(CellCenter(cell), CellCenter(next)))
            {
                parent[next] = cell;
                open.push(next);
            }
        }
    }
    if (parent[finish] < 0)
    {
        return {};
    }

    std::vector<Vec3> route{destination};
    for (int cell = finish; cell != start; cell = parent[cell])
    {
        route.push_back(CellCenter(cell));
    }
    route.push_back(CellCenter(start));
    return route;
}

Vec3 FirstLevel::OwlDeparture(Vec3 home) const
{
    Vec3 departure = home;
    float nearest = std::numeric_limits<float>::max();
    const auto consider = [&](Vec3 point)
    {
        const int cell = CellIndex(point);
        const float distance = Distance(point, home);
        if (distance < nearest && cell >= 0 && groundBiomes[cell] == Biome::Forest &&
            cells[cell] == 0 && CanWalk(point))
        {
            departure = point;
            nearest = distance;
        }
    };

    const Vec3 offsets[] = {{0.f, 0.f, 1.7f}, {0.f, 0.f, -1.7f}, {1.7f, 0.f, 0.f}, {-1.7f, 0.f, 0.f}};
    const auto considerTree = [&](Vec3 tree)
    {
        if (Distance(tree, home) < nearest + 1.7f)
        {
            for (Vec3 offset : offsets)
            {
                consider(tree + offset);
            }
        }
    };
    for (const auto& resource : resources)
    {
        if (resource.KeepsTree() || (resource.Item() == ResourceItem::Wood && !resource.Depleted()))
        {
            considerTree(resource.position);
        }
    }
    for (int cell = 0; cell < CellCount; ++cell)
    {
        if (cells[cell] == 1 && IsTreeObstacle(cell))
        {
            considerTree(ObstaclePosition(cell));
        }
    }
    for (const auto& house : houses)
    {
        consider(house.position + houseApproachOffset);
    }
    return departure;
}

std::vector<Vec3> FirstLevel::FindResidentShade(Vec3 from) const
{
    const bool inBase = InBaseCamp(from);
    Vec3 nearest{}, direct{};
    float nearestDistance = 20.f;
    float directDistance = nearestDistance;
    bool found = false;
    const auto consider = [&](Vec3 point)
    {
        const float distance = Distance(from, point);
        if (distance >= directDistance || InBaseCamp(point) != inBase || !CanWalk(point))
        {
            return;
        }
        if (distance < nearestDistance)
        {
            nearest = point;
            nearestDistance = distance;
            found = true;
        }
        if (ClearSegment(from, point))
        {
            direct = point;
            directDistance = distance;
        }
    };

    DayNightShadowController light;
    light.Update(TimeWeatherManager::Instance().State());
    const Vec3 sun = light.State().toSun;
    const float length = std::max(.001f, std::sqrt(sun.x * sun.x + sun.z * sun.z));
    const Vec3 shade{-sun.x / length, 0.f, -sun.z / length};
    const Vec3 side{shade.z, 0.f, -shade.x};
    const auto considerTree = [&](Vec3 tree)
    {
        if (Distance(from, tree) < 22.f)
        {
            consider(tree + shade * 1.85f);
            consider(tree + shade * 1.55f + side * .8f);
            consider(tree + shade * 1.55f - side * .8f);
        }
    };
    for (const auto& resource : resources)
    {
        if (resource.KeepsTree() || (resource.Item() == ResourceItem::Wood && !resource.Depleted()))
        {
            considerTree(resource.position);
        }
    }
    if (!inBase)
    {
        for (int cell = 0; cell < CellCount; ++cell)
        {
            if (cells[cell] == 1 && IsTreeObstacle(cell))
            {
                considerTree(ObstaclePosition(cell));
            }
        }
    }
    if (directDistance < 20.f)
    {
        return {direct};
    }
    return found && !inBase ? ResidentRoute(from, nearest) : std::vector<Vec3>{};
}

void FirstLevel::ChooseVisitorFurniture(const World& world, Vec3 from, AnimalNPC& animal)
{
    float best = 12.f;
    for (const auto& facility : home.facilities)
    {
        if ((!IsSeat(facility.decoration) && facility.DisplayCapacity() == 0) ||
            !InBaseCamp(facility.position) || Distance(from, facility.position) > best + 2.f ||
            !world.ActorActive(facility.ActorName(seed)))
        {
            continue;
        }
        const bool occupied = seat.facility == facility.id ||
                              std::any_of(animals.begin(), animals.end(), [&](const AnimalNPC& visitor)
                              {
                                  return visitor.furnitureVisit == facility.id;
                              });
        if (occupied)
        {
            continue;
        }

        const Vec3 half = FurnitureSize(facility.decoration).HalfSize(facility.quarterTurns);
        const Vec3 offsets[] = {{half.x + .55f, 0.f, 0.f}, {-half.x - .55f, 0.f, 0.f},
                                {0.f, 0.f, half.z + .55f}, {0.f, 0.f, -half.z - .55f}};
        for (Vec3 offset : offsets)
        {
            const Vec3 point = facility.position + offset;
            const float distance = Distance(from, point);
            if (distance >= best || !InBaseCamp(point) || NearTravelHatch(point) ||
                !ClearSegment(from, point))
            {
                continue;
            }
            best = distance;
            animal.furnitureVisit = facility.id;
            animal.wanderGoal = point;
            animal.hasWanderGoal = true;
        }
    }
}

void FirstLevel::UpdateResidents(World& world, float dt)
{
    CpuScope scope(CpuMetric::Residents);
    const auto& climate = TimeWeatherManager::Instance().State();
    const int day = static_cast<int>(climate.dayOfYear);
    for (auto& animal : animals)
    {
        if (animal.lastConversationDay != day)
        {
            animal.lastConversationDay = -1;
        }
    }
    // Shelter selection may use the existing route finder. Limit searches across the whole update.
    bool searchedShelter = false;
    bool searchedFurniture = false;
    bool searchedStormHome = false;
    const bool storm = climate.HasPrecipitation();
    std::array<bool, 6> stormOutdoorSpecies{};
    for (size_t i = 0; i < residents.size(); ++i)
    {
        const auto name = "resident/" + std::to_string(i);
        auto& resident = residents[i];
        auto& animal = animals[i];
        animal.walking = false;
        animal.running = false;
        Biome habitat{};
        const bool hasHabitatType = animal.PreferredBiome(habitat);
        ResidentShelter shelter = ResidentShelter::None;
        if (hasHabitatType && (animal.visitingBase || ResidentOnSchedule(animal, climate)))
        {
            shelter = storm ? ResidentShelter::Precipitation :
                      climate.hour >= 12. && climate.hour < 18. && animal.IsHot(climate)
                          ? ResidentShelter::Shade : ResidentShelter::None;
        }
        if (shelter != animal.shelter)
        {
            animal.shelter = shelter;
            animal.shelterRoute.clear();
            animal.atShelter = false;
            animal.shelterRetry = 0.f;
            animal.hasWanderGoal = false;
            animal.furnitureVisit = 0;
            animal.furniturePause = 0.f;
            if (shelter == ResidentShelter::Precipitation)
            {
                animal.wanderWait = 0.f;
            }
        }
        if (!animal.visitingBase && Terrain() == WorldTerrain::CampsiteOnly && animal.hasHabitat &&
            !world.scene.WasDestroyed(name))
        {
            const bool talking = dialogueResident == static_cast<int>(i) ||
                                 (speakingResident == static_cast<int>(i) && conversationGestureRemaining > 0.f) ||
                                 (giftExchange.resident == static_cast<int>(i) && giftExchange.remaining > 0.f);
            const bool regularSchedule = ResidentOnSchedule(animal, climate);
            const bool tutorialRabbit = baseTutorial.stage == BaseTutorialStage::Greeting &&
                                        animal.species == AnimalSpecies::Rabbit;
            // Keep an outdoor resident of each scheduled species, then split the rest.
            const auto species = static_cast<unsigned>(animal.species);
            const bool firstOutdoor = regularSchedule && storm && !stormOutdoorSpecies[species];
            stormOutdoorSpecies[species] |= regularSchedule && storm;
            const bool stormRetreat = regularSchedule && storm && !firstOutdoor && i % 2 == 0 && !tutorialRabbit;
            const bool scheduled = regularSchedule && !stormRetreat;
            animal.stormReturnRetry = stormRetreat ? std::max(0.f, animal.stormReturnRetry - dt) : 0.f;
            if (!regularSchedule && animal.schedule == ResidentSchedule::Uninitialized)
            {
                animal.schedule = ResidentSchedule::Indoors;
            }
            if (stormRetreat && animal.schedule == ResidentSchedule::Uninitialized)
            {
                animal.schedule = ResidentSchedule::Outdoors;
                animal.activityOrigin = resident.home;
            }
            if (scheduled && animal.schedule != ResidentSchedule::Outdoors)
            {
                const int house = animal.returnHouse;
                const bool leavingHouse = animal.schedule == ResidentSchedule::Indoors && house >= 0;
                bool usedDoor = false;
                if (leavingHouse)
                {
                    const Vec3 exit = houses[house].position + houseApproachOffset;
                    const int cell = CellIndex(exit);
                    Biome preferred{};
                    usedDoor = cell >= 0 && CanWalk(exit) &&
                               (!animal.PreferredBiome(preferred) || groundBiomes[cell] == preferred);
                    resident.position = usedDoor ? exit : resident.home;
                    animal.heading = 0.f;
                }
                if (animal.species == AnimalSpecies::Owl && animal.schedule != ResidentSchedule::Returning &&
                    !usedDoor)
                {
                    resident.position = OwlDeparture(resident.home);
                }
                animal.activityOrigin = leavingHouse || animal.species == AnimalSpecies::Owl
                                            ? resident.position : resident.home;
                animal.schedule = ResidentSchedule::Outdoors;
                animal.returnRoute.clear();
                animal.returnHouse = -1;
                animal.hasWanderGoal = false;
            }
            if (!scheduled && !talking && animal.schedule == ResidentSchedule::Outdoors &&
                (!stormRetreat || (!searchedStormHome && animal.stormReturnRetry <= 0.f)))
            {
                if (stormRetreat)
                {
                    searchedStormHome = true;
                    animal.stormReturnRetry = 4.f;
                }
                animal.hasWanderGoal = false;
                animal.returnHouse = -1;
                float nearest = std::numeric_limits<float>::max();
                for (size_t house = 0; house < houses.size(); ++house)
                {
                    if (!world.ActorActive("house/" + std::to_string(house)))
                    {
                        continue;
                    }

                    // The house mesh door faces +Z. Stop outside the collider before stepping into the doorway.
                    const Vec3 approach = houses[house].position + houseApproachOffset;
                    const float distance = Distance(resident.position, approach);
                    if (distance >= nearest)
                    {
                        continue;
                    }
                    auto route = ResidentRoute(resident.position, approach);
                    if (!route.empty())
                    {
                        animal.returnRoute = std::move(route);
                        animal.returnHouse = static_cast<int>(house);
                        nearest = distance;
                    }
                }
                if (animal.returnHouse >= 0)
                {
                    const Vec3 door = houses[animal.returnHouse].position + houseDoorOffset;
                    animal.returnRoute.insert(animal.returnRoute.begin(), door);
                }
                else if (!stormRetreat)
                {
                    animal.returnRoute = ResidentRoute(resident.position, resident.home);
                }
                if (!stormRetreat || !animal.returnRoute.empty())
                {
                    animal.schedule = animal.returnRoute.empty() ? ResidentSchedule::Indoors
                                                                 : ResidentSchedule::Returning;
                }
            }
            if (animal.schedule == ResidentSchedule::Returning && !talking)
            {
                const Vec3 target = animal.returnRoute.back();
                const Vec3 delta = target - resident.position;
                const float remaining = Distance(target, resident.position);
                const float stride = std::min(remaining, dt * (storm ? 4.2f : 2.4f));
                const Vec3 next = resident.position + delta * (stride / std::max(.0001f, remaining));
                const bool entering = animal.returnHouse >= 0 && animal.returnRoute.size() == 1;
                if (entering || ClearSegment(resident.position, next))
                {
                    resident.position = next;
                    if (stride > 0.f)
                    {
                        animal.heading = std::atan2(delta.x, delta.z);
                        animal.walking = true;
                        animal.running = storm;
                        animal.walkPhase = std::fmod(animal.walkPhase + stride * (storm ? 4.f : 4.8f), 6.2831853f);
                    }
                    if (remaining <= stride)
                    {
                        animal.returnRoute.pop_back();
                    }
                }
                else
                {
                    const bool hasHouse = animal.returnHouse >= 0;
                    const Vec3 destination = hasHouse ? houses[animal.returnHouse].position + houseApproachOffset
                                                      : resident.home;
                    animal.returnRoute = ResidentRoute(resident.position, destination);
                    if (hasHouse && !animal.returnRoute.empty())
                    {
                        const Vec3 door = houses[animal.returnHouse].position + houseDoorOffset;
                        animal.returnRoute.insert(animal.returnRoute.begin(), door);
                    }
                    else
                    {
                        animal.returnHouse = -1;
                    }
                }
                if (animal.returnRoute.empty())
                {
                    animal.schedule = stormRetreat && animal.returnHouse < 0 ? ResidentSchedule::Outdoors
                                                                             : ResidentSchedule::Indoors;
                }
                continue;
            }
            if (!scheduled && !(stormRetreat && animal.schedule == ResidentSchedule::Outdoors))
            {
                continue;
            }
        }
        if (!world.ActorActive(name))
        {
            continue;
        }
        const bool hurrying = animal.shelter == ResidentShelter::Precipitation;
        if (!resident.wander || dialogueResident == static_cast<int>(i) ||
            (!hurrying && Distance(world.player, resident.position) < 2.3f) ||
            (speakingResident == static_cast<int>(i) && conversationGestureRemaining > 0) ||
            (giftExchange.resident == static_cast<int>(i) && giftExchange.remaining > 0.f))
        {
            continue;
        }
        // Storm movement is handled by the indoor return route or continuous outdoor roaming.
        if (animal.shelter == ResidentShelter::Shade)
        {
            if (animal.atShelter && Distance(resident.position, animal.shelterGoal) <= .20f)
            {
                continue;
            }
            animal.atShelter = false;
            animal.shelterRetry -= dt;
            if (animal.shelterRoute.empty() && animal.shelterRetry <= 0.f && !searchedShelter)
            {
                searchedShelter = true;
                animal.shelterRetry = 4.f + static_cast<float>(i % 5) * .3f;
                animal.shelterRoute = FindResidentShade(resident.position);
                if (!animal.shelterRoute.empty())
                {
                    animal.shelterGoal = animal.shelterRoute.front();
                    animal.hasWanderGoal = false;
                }
            }
            if (!animal.shelterRoute.empty())
            {
                const Vec3 target = animal.shelterRoute.back();
                const Vec3 delta = target - resident.position;
                const float remaining = Distance(target, resident.position);
                const float stride = std::min(remaining, dt * 2.1f);
                const Vec3 next = resident.position + delta * (stride / std::max(.0001f, remaining));
                if (ClearSegment(resident.position, next))
                {
                    resident.position = next;
                    if (stride > 0.f)
                    {
                        animal.heading = std::atan2(delta.x, delta.z);
                        animal.walking = true;
                        animal.walkPhase = std::fmod(animal.walkPhase + stride * 4.8f, 6.2831853f);
                    }
                    if (remaining <= stride)
                    {
                        animal.shelterRoute.pop_back();
                        animal.atShelter = animal.shelterRoute.empty();
                    }
                }
                else
                {
                    animal.shelterRoute.clear();
                }
                continue;
            }
        }
        const bool restricted = Terrain() == WorldTerrain::CampsiteOnly && hasHabitatType;
        const Vec3 origin = animal.visitingBase ? BaseCampCenter()
                            : Terrain() == WorldTerrain::CampsiteOnly ? animal.activityOrigin : resident.home;
        const auto valid = [&](Vec3 point)
        {
            if (animal.visitingBase)
            {
                return InBaseCamp(point) && CanWalk(point);
            }
            const int cell = CellIndex(point);
            return cell >= 0 && (!restricted || groundBiomes[cell] == habitat) &&
                   (hurrying || cells[cell] == 0) && CanWalk(point);
        };
        if (animal.visitingBase && !hurrying)
        {
            if (animal.furnitureVisit)
            {
                const auto* furniture = home.Find(animal.furnitureVisit);
                if (!furniture || seat.facility == animal.furnitureVisit ||
                    !world.ActorActive(furniture->ActorName(seed)))
                {
                    animal.furnitureVisit = 0;
                    animal.furniturePause = 0.f;
                    animal.hasWanderGoal = false;
                }
                else if (animal.furniturePause > 0.f)
                {
                    animal.furniturePause -= dt;
                    if (animal.furniturePause > 0.f)
                    {
                        continue;
                    }
                    animal.furnitureVisit = 0;
                    animal.furnitureCooldown = 5.f + static_cast<float>(i % 5);
                }
            }
            animal.furnitureCooldown -= dt;
            if (!animal.furnitureVisit && animal.furnitureCooldown <= 0.f && !searchedFurniture)
            {
                searchedFurniture = true;
                animal.furnitureCooldown = 7.f + static_cast<float>(i % 5);
                ChooseVisitorFurniture(world, resident.position, animal);
            }
        }
        if (!animal.hasWanderGoal)
        {
            animal.wanderWait -= dt;
            if (animal.wanderWait > 0.f)
                continue;
            std::minstd_rand random(animal.wanderSeed);
            std::uniform_real_distribution<float> angle(0.f, 6.2831853f);
            std::uniform_real_distribution<float> range(hurrying ? 1.4f : 3.f, 8.f);
            const float startAngle = hurrying ? angle(random) : 0.f;
            for (int attempt = 0; attempt < 6; ++attempt)
            {
                const float direction = hurrying ? startAngle + attempt * 1.04719755f : angle(random);
                const Vec3 offset = Vec3{std::sin(direction), 0, std::cos(direction)} * range(random);
                const Vec3 goal = resident.position + offset;
                if (Distance(goal, origin) > 22.f || !valid(goal))
                    continue;
                const int steps = static_cast<int>(std::ceil(Distance(goal, resident.position) / .4f));
                bool clear = true;
                for (int step = 1; step < steps && clear; ++step)
                    clear = valid(resident.position + offset * (static_cast<float>(step) / steps));
                if (clear)
                {
                    animal.wanderGoal = goal;
                    animal.hasWanderGoal = true;
                    break;
                }
            }
            animal.wanderSeed = random();
            animal.wanderWait = hurrying ? (animal.hasWanderGoal ? 0.f : .10f)
                                        : .45f + static_cast<float>(animal.wanderSeed % 1200) * .001f;
        }
        if (!animal.hasWanderGoal)
            continue;
        const Vec3 delta = animal.wanderGoal - resident.position;
        const float remaining = Distance(animal.wanderGoal, resident.position);
        const float stride = std::min(remaining, dt * (hurrying ? 3.25f : 1.65f));
        const Vec3 next = resident.position + delta * (stride / std::max(.0001f, remaining));
        if (valid(next) && ClearSegment(resident.position, next))
        {
            resident.position = next;
            animal.heading = std::atan2(delta.x, delta.z);
            animal.walking = stride > 0.f;
            animal.running = animal.walking && hurrying;
            animal.walkPhase = std::fmod(animal.walkPhase + stride * (hurrying ? 4.f : 4.8f), 6.2831853f);
            animal.hasWanderGoal = remaining > stride;
            if (!animal.hasWanderGoal && animal.furnitureVisit)
            {
                animal.furniturePause = 3.5f + static_cast<float>(i % 5) * .5f;
                if (const auto* furniture = home.Find(animal.furnitureVisit))
                {
                    const Vec3 look = furniture->position - resident.position;
                    animal.heading = std::atan2(look.x, look.z);
                }
            }
        }
        else
        {
            animal.hasWanderGoal = false;
            animal.furnitureVisit = 0;
            animal.furniturePause = 0.f;
        }
    }
}

void FirstLevel::StartGiftExchange(World& world, size_t resident, ResourceItem item, bool playerReceives)
{
    if (stats.health <= 0 || deathTimer > 0 || !world.ActorActive("resident/" + std::to_string(resident)) ||
        Distance(world.player, residents[resident].position) > 3.2f)
    {
        return;
    }

    const Vec3 toward = residents[resident].position - world.player;
    if (Distance(world.player, residents[resident].position) > .05f)
    {
        world.yaw = std::atan2(toward.x, toward.z);
    }
    world.giraffe.Cancel();
    world.neckAction.Reset();
    pickupVisual = consumeVisual = 0.f;
    giftExchange = {static_cast<int>(resident), item, GiftExchangeDuration, playerReceives};
}

std::string FirstLevel::ConversationReward(World& world, size_t resident, std::string* rewardLine)
{
    auto& animal = animals[resident];
    const auto& weather = TimeWeatherManager::Instance().State();
    const int gain = animal.RewardConversation(weather.dayOfYear, stats);
    const char* name = residents[resident].name ? residents[resident].name : "주민";
    if (gain)
    {
        RecordMonitorEvent("resident-event", name, "하루 첫 대화 · 호감도 +" + std::to_string(gain));
    }
    const bool completesTutorial = gain > 0 && baseTutorial.stage == BaseTutorialStage::Greeting;
    CompleteBaseGreeting(gain);
    ReactToAffectionGain(resident, gain);
    const char* cold = animal.IsCold(weather) ? " · 몸을 떨고 있다. 방한 의류가 필요해 보인다." : "";
    std::string reward;
    struct StageReward
    {
        ResourceItem item;
        int count;
    };
    constexpr StageReward bear[] = {
        {ResourceItem::Wood, 10}, {ResourceItem::HoneySkewer, 2}, {ResourceItem::WinterCoat, 1}
    };
    constexpr StageReward rabbit[] = {
        {ResourceItem::PlantFiber, 10}, {ResourceItem::MushroomSoup, 2}, {ResourceItem::FiberBag, 1}
    };
    constexpr StageReward meerkat[] = {
        {ResourceItem::Clay, 10}, {ResourceItem::CoconutTreat, 2}, {ResourceItem::Umbrella, 1}
    };
    constexpr StageReward owl[] = {
        {ResourceItem::Wood, 10}, {ResourceItem::OwlCloak, 1}, {ResourceItem::NightLantern, 1}
    };

    const StageReward* stages = nullptr;
    switch (animal.species)
    {
    case AnimalSpecies::Bear:
        stages = bear;
        break;
    case AnimalSpecies::Rabbit:
        stages = rabbit;
        break;
    case AnimalSpecies::Meerkat:
        stages = meerkat;
        break;
    case AnimalSpecies::Owl:
        stages = owl;
        break;
    default:
        break;
    }
    bool receivedReward = false;
    bool bagFull = false;
    while (stages && animal.rewardStage < 3 && animal.affection >= AnimalNPC::RewardThresholds[animal.rewardStage])
    {
        const auto& stage = stages[animal.rewardStage];
        const auto items = std::string(HarvestableObject::Name(stage.item)) + " ×" + std::to_string(stage.count);
        if (!inventory.Add(stage.item, stage.count))
        {
            bagFull = true;
            RecordMonitorEvent("resident-event", name, "보상 지급 보류 · 가방 공간 부족 · " + items);
            reward += " · 선물을 주고 싶은데 공간이 없네. 자리가 생기면 다시 와!";
            break;
        }
        ++animal.rewardStage;
        RecordMonitorEvent("resident-event", name, "보상 지급 · " + items);
        if (!receivedReward)
        {
            StartGiftExchange(world, resident, stage.item, true);
        }
        receivedReward = true;
        reward += " · 보상: " + items;
    }
    if (rewardLine)
    {
        if (receivedReward && bagFull)
        {
            *rewardLine = "선물이야! 나머지는 가방에 자리가 생기면 줄게.";
        }
        else if (receivedReward)
        {
            *rewardLine = "선물이야! 받아 줘.";
        }
        else if (bagFull)
        {
            *rewardLine = "선물을 주고 싶은데 공간이 없네. 자리가 생기면 다시 와!";
        }
    }
    return (gain > 0 ? " · 오늘의 대화: 호감도 +" + std::to_string(gain) +
                          " (" + std::to_string(animal.affection) + "/100)" + cold
                    : cold) + reward +
           (completesTutorial ? " · 시작 안내 완료! 이제 자유롭게 탐험하세요." : "");
}

void FirstLevel::ReactToAffectionGain(size_t resident, int gain)
{
    if (gain > 0)
    {
        speakingResident = static_cast<int>(resident);
        dislikedGiftReaction = false;
        conversationGestureRemaining = ConversationGestureDuration;
    }
}

bool FirstLevel::CanInviteResident(size_t index) const
{
    return HasBaseCamp() && !animals[index].visitingBase && animals[index].affection >= 99;
}

bool FirstLevel::ResidentInvitationPending() const
{
    return dialogueResident >= 0 && dialogueLine == InvitationDialogueLine;
}

bool FirstLevel::FindBaseVisitorPosition(size_t index, Vec3& position) const
{
    const Vec3 center = BaseCampCenter();
    constexpr size_t side = 5;
    for (size_t offset = 0; offset < side * side; ++offset)
    {
        const size_t slot = (index * 7 + offset) % (side * side);
        const Vec3 candidate = center + Vec3{4.f * (static_cast<int>(slot % side) - 2), 0.f,
                                            4.f * (static_cast<int>(slot / side) - 2)};
        if (Distance(candidate, center) < 2.5f || NearTravelHatch(candidate) || !CanWalk(candidate))
        {
            continue;
        }

        bool occupied = false;
        for (size_t other = 0; other < animals.size(); ++other)
        {
            if (other != index && animals[other].visitingBase &&
                Distance(candidate, residents[other].position) < 2.f)
            {
                occupied = true;
                break;
            }
        }
        if (!occupied)
        {
            position = candidate;
            return true;
        }
    }
    return false;
}

void FirstLevel::ResolveResidentInvitation(World& world, bool accepted)
{
    const size_t index = static_cast<size_t>(dialogueResident);
    auto& resident = residents[index];
    auto& animal = animals[index];
    if (!CanInviteResident(index) || Distance(world.player, resident.position) >= 3.f ||
        !ClearSegment(world.player, resident.position))
    {
        dialogueResident = -1;
        Notify("주민에게 가까이 다가가 다시 말을 걸어 주세요.");
        return;
    }
    if (!accepted)
    {
        declinedInvitation = true;
        dialogueLine = 0;
        Notify("좋아, 다음에 놀러 갈게!");
        return;
    }

    Vec3 position;
    if (!FindBaseVisitorPosition(index, position))
    {
        Notify("거점에 돌아다닐 공간이 부족해요. 시설을 옮긴 뒤 다시 초대해 주세요.");
        return;
    }

    animal.visitingBase = true;
    animal.hasWanderGoal = false;
    animal.walking = false;
    animal.wanderWait = .6f;
    animal.returnRoute.clear();
    animal.returnHouse = -1;
    animal.shelter = ResidentShelter::None;
    animal.shelterRoute.clear();
    animal.atShelter = false;
    animal.shelterRetry = 0.f;
    resident.position = position;
    resident.wander = true;
    dialogueResident = -1;
    rewardDialogue.clear();
    Notify("고마워! 거점 마을에서 보자.");
}

std::string FirstLevel::ResidentDialogueText() const
{
    if (ResidentInvitationPending())
    {
        return "너희 거점 마을에 놀러 가도 될까?  [1] 수락  [2] 거절";
    }
    if (dialogueLine == 3)
    {
        return rewardDialogue;
    }
    if (dialogueLine == 0)
    {
        if (dialogueResident >= 0)
        {
            const auto& weather = TimeWeatherManager::Instance().State();
            if (weather.raining)
            {
                return "비가 꽤 세네. 우산이 필요하겠어!";
            }
            if (weather.weather == SeasonalWeather::Snow)
            {
                return "눈이 계속 내리네. 손이 시려워!";
            }
        }
        return dialogueResident >= 0 ? residents[dialogueResident].line : "안녕! 이 길에서 만나다니 반가워.";
    }
    if (dialogueLine == 1 && dialogueResident >= 0)
    {
        const auto& animal = animals[dialogueResident];
        const auto& weather = TimeWeatherManager::Instance().State();
        if (weather.raining)
        {
            return "비가 꽤 오네. 서둘러 비를 피해야겠어.";
        }
        if (weather.weather == SeasonalWeather::Snow)
        {
            return "눈을 피해서 따뜻한 곳으로 가야겠어.";
        }
        if (animal.shelter == ResidentShelter::Shade)
        {
            return animal.atShelter ? "그늘에 있으니 한결 낫네. 너도 여기서 잠깐 쉬어 가."
                                    : "햇볕이 뜨겁네. 근처 나무 그늘에서 좀 쉬어야겠어.";
        }
        if (animal.visitingBase)
        {
            const auto* furniture = home.Find(animal.furnitureVisit);
            if (furniture && furniture->decoration == ResourceItem::WoodenShelf)
            {
                for (int slot = 0; slot < furniture->DisplayCapacity(); ++slot)
                {
                    if (furniture->storage.At(slot).count > 0)
                    {
                        return "선반에 진열해 둔 물건들 구경했어. 다음엔 뭐가 놓여 있을까?";
                    }
                }
                return "이 선반에 네가 아끼는 물건을 진열하면 좋겠다.";
            }
            if (furniture && IsSeat(furniture->decoration))
            {
                return "여기 의자가 있으니 잠깐 쉬어 가기 좋네.";
            }
            if (furniture && furniture->decoration == ResourceItem::TeaTable)
            {
                return "이 티테이블에서 차 한 잔 나누면 좋겠다.";
            }
            return "이곳에 놀러 오는 게 좋아. 다음엔 어떻게 꾸며져 있을지 궁금해!";
        }
    }
    return dialogueLine == 1 ? "어떤 곳을 둘러보고 있었어?" : "이야기 나눠서 즐거웠어. 또 만나자!";
}

bool FirstLevel::ResidentDialogueAnchor(const World& world, Vec3& anchor) const
{
    if (dialogueResident < 0 && dialogueVisitor.empty())
    {
        return false;
    }
    const auto id = dialogueResident >= 0 ? "resident/" + std::to_string(dialogueResident) : dialogueVisitor;
    const Actor* actor = world.scene.Find(id);
    const Vec3 position = actor ? world.scene.WorldPosition(actor->Id()) : dialoguePosition;
    const auto* animal = dialogueResident >= 0 ? &animals[dialogueResident] : nullptr;
    const float height = (animal && animal->species == AnimalSpecies::Meerkat ? 3.1f : 3.85f) *
                         (animal ? animal->appearance.size : 1.f);
    anchor = position + Vec3{0, height, 0};
    return true;
}

bool FirstLevel::AdvanceResidentDialogue(World& world)
{
    Vec3 anchor;
    if (!ResidentDialogueAnchor(world, anchor))
    {
        dialogueResident = -1;
        dialogueVisitor.clear();
        return false;
    }
    if (ResidentInvitationPending())
    {
        return true;
    }
    if (dialogueLine == 3)
    {
        rewardDialogue.clear();
        if (dialogueResident >= 0 && !declinedInvitation && CanInviteResident(dialogueResident))
        {
            dialogueLine = InvitationDialogueLine;
        }
        else
        {
            dialogueResident = -1;
        }
        return true;
    }
    if (++dialogueLine < 3)
    {
        return true;
    }

    if (dialogueResident >= 0)
    {
        const int resident = dialogueResident;
        rewardDialogue.clear();
        auto reward = ConversationReward(world, resident, &rewardDialogue);
        if (rewardDialogue.empty())
        {
            if (!declinedInvitation && CanInviteResident(resident))
            {
                dialogueLine = InvitationDialogueLine;
            }
            else
            {
                dialogueResident = -1;
            }
        }
        if (intro.Active() && intro.stage == 5)
        {
            intro.talked = true;
            intro.resident = resident;
            intro.talkRewarded = true;
            reward += " · 같은 주민 위로 목재를 드래그해 선물";
        }
        if (!reward.empty())
        {
            Notify(reward);
        }
    }
    else
    {
        const auto* visitor = infiniteWorld.FindHuman(dialogueVisitor);
        const int previousAmity = visitor ? visitor->amity : 0;
        Notify(infiniteWorld.InteractHuman(dialogueVisitor, world.player, inventory, world.scene));
        if (visitor)
        {
            CompleteBaseGreeting(visitor->amity - previousAmity);
        }
        dialogueVisitor.clear();
    }
    return true;
}

bool FirstLevel::CanFillBucket(Vec3 position) const
{
    if (inventory.Tool() != ResourceItem::Bucket || InBaseCamp(position) ||
        TimeWeatherManager::Instance().State().LakeFrozen())
    {
        return false;
    }

    static const Vec3 directions[] = {{1, 0, 0}, {0, 0, 1}, {-1, 0, 0}, {0, 0, -1},
                                   {.7071f, 0, .7071f}, {-.7071f, 0, .7071f},
                                   {-.7071f, 0, -.7071f}, {.7071f, 0, -.7071f}};
    for (const Vec3 direction : directions)
    {
        for (float reach : {.5f, 1.f, 1.5f, 2.f})
        {
            const Vec3 target = position + direction * reach;
            const int cell = CellIndex(target);
            const bool water = cell >= 0 ? cells[cell] == 2 : infiniteWorld.IsLakeWater(target);
            if (water && ClearSegment(position, position + direction * std::max(0.f, reach - .7f)))
            {
                return true;
            }
        }
    }
    return false;
}

void FirstLevel::Interact(World& world, bool developerCompletion)
{
    if (!developerCompletion && InteractBoss(world))
    {
        return;
    }
    if (!developerCompletion && InteractFacility(world))
    {
        return;
    }
    CpuScope scope(CpuMetric::Interaction);
    if (!developerCompletion && CanFillBucket(world.player) && inventory.FillBucket())
    {
        world.giraffe.Cancel();
        world.neckAction.Reset();
        harvestSoundPosition = world.player;
        pendingHarvestSound = HarvestSound::BucketFill;
        Notify("양동이에 호숫물을 담았습니다.");
        return;
    }
    if (intro.Active())
    {
        if (intro.stage == 6)
        {
            humanInteractionTarget = infiniteWorld.NearestCivilian(world.player, world.scene);
            if (!humanInteractionTarget.empty())
            {
                world.giraffe.Cancel();
                world.neckAction.Reset();
                return;
            }
        }
        int nearest = -1;
        float distance = 2.5f;
        for (size_t i = 0; i < residents.size(); ++i)
        {
            const float candidate = Distance(world.player, residents[i].position);
            if (intro.stage == 5 && !animals[i].Active(TimeWeatherManager::Instance().State()))
            {
                continue;
            }
            if (candidate < distance && world.ActorActive("resident/" + std::to_string(i)) &&
                ClearSegment(world.player, residents[i].position))
            {
                nearest = static_cast<int>(i);
                distance = candidate;
            }
        }
        world.residentGreetingPending = nearest >= 0;
        if (nearest >= 0)
        {
            dialogueResident = nearest;
            dialoguePosition = residents[nearest].position;
            dialogueLine = 0;
            world.giraffe.Cancel();
            world.neckAction.Reset();
        }
        else
        {
            Notify("박박사: H로 현재 단계 설명을 다시 볼 수 있어.");
        }
        return;
    }
    if (welcomeActive && !welcomeComplete)
    {
        if (welcomeResin && welcomeStone && !welcomeRepaired && residents.size() > 1 &&
            world.ActorActive("resident/1") && Distance(world.player, residents[1].position) < 2.8f &&
            ClearSegment(world.player, residents[1].position))
        {
            world.residentGreetingPending = true;
            welcomeRepaired = true;
            Notify("브루노: 수리는 끝났어! 광장의 환영등에 다가가 R로 밝혀 줘." + ConversationReward(world, 1));
        }
        else if (welcomeRepaired && Distance(world.player, {}) < 2.5f && ClearSegment(world.player, {}))
        {
            welcomeComplete = true;
            questCompleteSoundPending = true;
            world.friendships = std::max(world.friendships, 2);
            world.finishedTime = world.elapsed;
            Notify(
                "가시울의 첫 불빛이 켜졌습니다! 튜토리얼 완료 — 자유 생활과 피프의 선택 의뢰를 즐겨 보세요.");
        }
        else
        {
            Notify("피프: 노란 수지·햇돌을 클릭해 모으고, 파란 표식의 브루노에게 가져가 줘.");
        }
        noticeTimer = 8;
        SyncWelcome(world);
        return;
    }
    if (!developerCompletion && InteractCookingErrand(world))
    {
        return;
    }
    dialogueVisitor = developerCompletion ? "" : infiniteWorld.NearestCivilian(world.player, world.scene);
    dialogueLine = 0;
    if (!dialogueVisitor.empty())
    {
        dialoguePosition = infiniteWorld.FindHuman(dialogueVisitor)->position;
        world.giraffe.Cancel();
        world.neckAction.Reset();
        return;
    }
    if (developerCompletion ||
        ((Terrain() != WorldTerrain::CampsiteOnly || errandActive || GuardCleared()) &&
         world.ActorActive("resident/0") && Distance(world.player, GuidePosition()) < 2.8f &&
         ClearSegment(world.player, GuidePosition())))
    {
        world.residentGreetingPending = !developerCompletion;
        if (GuardCleared())
        {
            guardActive = false;
            guardCompleted = true;
            questCompleteSoundPending = !developerCompletion;
            enemies.clear();
            stats.gold = std::min(1000000, stats.gold + 12);
            Notify("피프: 숲길이 안전해졌어. 고마워! 금화 +12");
        }
        else if (!errandActive)
        {
            errandActive = true;
            herbsCollected.fill(false);
            Notify("피프: 이웃의 차에 쓸 약초를 세 곳에서 모아 줄래? 노란 점을 따라가 봐.");
        }
        else if (std::all_of(herbsCollected.begin(),
                             herbsCollected.end(),
                             [](bool value)
                             {
                                 return value;
                             }))
        {
            errandActive = false;
            ++errandsCompleted;
            questCompleteSoundPending = !developerCompletion;
            stats.gold = std::min(1000000, stats.gold + 6);
            stats.potions = std::min(99, stats.potions + 1);
            if (errandsCompleted % 3 == 0)
                stats.charms = std::min(5, stats.charms + 1);
            Notify("피프: 고마워! 금화 +6 / 회복약 +1");
        }
        else
        {
            Notify("피프: 약초 세 곳을 모두 확인해 줘. 전투 없이도 충분히 성장할 수 있어.");
        }
        if (!developerCompletion)
        {
            notice += ConversationReward(world, 0);
        }
        return;
    }

    const int residentIndex = FindInteractionResident(world);
    if (residentIndex >= 0)
    {
        world.residentGreetingPending = true;
        dialogueResident = residentIndex;
        dialoguePosition = residents[residentIndex].position;
        declinedInvitation = false;
        dialogueLine = CanInviteResident(residentIndex) ? InvitationDialogueLine : 0;
        world.giraffe.Cancel();
        world.neckAction.Reset();
        return;
    }
    Notify("주민에게 다가가 R로 대화하거나 노란 약초 표식을 찾아보세요.");
}

int FirstLevel::FindInteractionResident(const World& world) const
{
    for (size_t index = 0; index < residents.size(); ++index)
    {
        const auto& resident = residents[index];
        if (world.ActorActive("resident/" + std::to_string(index)) &&
            Distance(world.player, resident.position) < 2.5f && ClearSegment(world.player, resident.position))
        {
            return static_cast<int>(index);
        }
    }
    return -1;
}

bool FirstLevel::CanShowWorldHover(const Input& input) const
{
    if (craftingOpen || baseShopOpen || openStorage || notebookOpen || dragSlot >= 0 ||
        dialogueResident >= 0 || !dialogueVisitor.empty() || IsFacilityKit(PlacementItem()))
    {
        return false;
    }
    const float x = input.pointerUIX;
    const float y = input.pointerUIY;
    const auto inside = [&](int left, int top, int width, int height)
    {
        return InventoryUILayout::Contains(x, y, left, top, width, height);
    };
    return !InventoryBarLayout::BarBounds().Contains(x, y) && !inside(650, 0, 630, 280) &&
           !inside(InventoryUILayout::ReturnLeft, InventoryUILayout::ReturnTop,
                   InventoryUILayout::ReturnSize, InventoryUILayout::ReturnSize) &&
           !inside(InventoryUILayout::CatalogButtonLeft, InventoryUILayout::CraftPageTop,
                   InventoryUILayout::CatalogButtonWidth, InventoryUILayout::CraftPageHeight);
}

void FirstLevel::AcceptGuardMission(World& world)
{
    if (intro.Active() || (welcomeActive && !welcomeComplete))
    {
        Notify("박박사: 학습 과정과 마을의 첫 불빛을 마친 뒤 선택 의뢰를 진행하자.");
        return;
    }
    if (!world.ActorActive("resident/0") || Distance(world.player, GuidePosition()) >= 2.8f)
        return;
    world.residentGreetingPending = true;
    if (errandsCompleted < 3 || guardActive || guardCompleted)
    {
        Notify(guardCompleted ? "피프: 숲길은 이제 안전해. 평소의 마을 생활을 즐겨 줘."
               : guardActive  ? "피프: 수락한 숲길 의뢰를 마치면 돌아와 줘."
                              : "피프: 생활 의뢰 세 번을 마치면 선택 숲길 의뢰를 부탁할게.");
        return;
    }

    guardActive = true;
    enemies.clear();
    for (Vec3 position : {Vec3{-32, 0, -24}, Vec3{-32, 0, -32}})
    {
        LevelEnemy enemy;
        enemy.actor.home = enemy.actor.position = enemy.nextWaypoint = position;
        enemy.actor.speed = 2.1f;
        enemy.level = stats.level;
        enemy.health = enemy.maxHealth = 32 + (enemy.level - 1) * 6;
        enemies.push_back(enemy);
    }
    Notify("선택 의뢰 수락: 북서쪽 숲길의 침입자 두 명을 정리하고 피프에게 돌아오세요.");
}

void FirstLevel::Notify(const std::string& message)
{
    notice = message;
    noticeTimer = 4.f;
}

Vec3 FirstLevel::NextStep(Vec3 from, Vec3 to) const
{
    CpuScope scope(CpuMetric::Navigation);
    int start = CellIndex(from), end = CellIndex(to);
    if (start < 0 || end < 0)
        return InfiniteWorldManager::NextStep(from,
                                              to,
                                              [&](Vec3 p)
                                              {
                                                  return CanWalk(p);
                                              });
    if (start < 0 || end < 0 || !CanWalk(from) || !CanWalk(to))
        return from;
    if (start == end)
        return to;

    std::array<int, CellCount> previous;
    previous.fill(-1);
    std::queue<int> open;
    open.push(start);
    previous[start] = start;
    while (!open.empty() && previous[end] < 0)
    {
        Profiler::Add(PerfCounter::NavigationNodes);
        int at = open.front();
        open.pop();
        for (int next : {at - 1, at + 1, at - Side, at + Side})
        {
            if (next < 0 || next >= CellCount || std::abs(at % Side - next % Side) > 1)
                continue;
            if (previous[next] >= 0 || !CanWalk(CellCenter(next)))
                continue;

            previous[next] = at;
            open.push(next);
        }
    }

    if (previous[end] < 0)
        return from;

    int next = end;
    while (previous[next] != start)
        next = previous[next];

    Vec3 waypoint = CellCenter(next);
    // Off-center actors first recenter if a diagonal shortcut clips a wall.
    return ClearSegment(from, waypoint) ? waypoint : CellCenter(start);
}

void FirstLevel::MovePlayer(World& world, const Input& input, float dt)
{
    world.giraffe.Update(world, input, dt);
}

bool FirstLevel::CanHarvest(const HarvestableObject& resource, Vec3 from, Vec3 head) const
{
    if (!resource.AvailableToHarvest() || !resource.InNeckRange(head))
        return false;
    if (InBaseCamp(from))
    {
        return InBaseCamp(resource.position) && Distance(from, resource.position) <= 5.f;
    }
    const int targetCell = CellIndex(resource.position);
    int steps = std::max(1, int(std::ceil(Distance(from, resource.position) / .2f)));
    for (int step = 0; step <= steps; ++step)
    {
        int cell = CellIndex(from + (resource.position - from) * (float(step) / steps));
        if (cell < 0 || cells[cell] == 3)
            return false;
        // The target tree's support is allowed; other solid terrain blocks the neck.
        if (cells[cell] == 1 && cell != targetCell)
            return false;
        if (cells[cell] == 2 && !resource.Aquatic())
            return false;
    }
    return true;
}

static FirstLevel::HarvestSound SoundForHarvest(ResourceItem item, HarvestResult result)
{
    using Sound = FirstLevel::HarvestSound;
    const bool collected = result == HarvestResult::Collected;
    if (item == ResourceItem::Wood)
    {
        return collected ? Sound::WoodSplit : Sound::WoodChop;
    }
    if (item == ResourceItem::Stone)
    {
        return collected ? Sound::StoneBreak : Sound::StoneHit;
    }
    if (item == ResourceItem::Carrot)
    {
        return collected ? Sound::CarrotPull : Sound::None;
    }
    return collected ? Sound::Gather : Sound::None;
}

bool FirstLevel::CanDismantleFacility(const HomeFacility& facility, Vec3 player) const
{
    const bool floor = IsFloorDecor(facility.decoration);
    const auto tool = floor ? ResourceItem::Pickaxe : ResourceItem::Axe;
    const bool starterFire = facility.kind == FacilityKind::Campfire && facility.id == 1 &&
                             Distance(facility.position, WorldManager::StarterFirePosition()) < .01f;
    const float distance = Distance(player, facility.position);
    if (starterFire || !inventory.Equipped(tool) || distance > 3.2f ||
        InBaseCamp(player) != InBaseCamp(facility.position))
    {
        return false;
    }
    Vec3 approach = floor ? facility.position : player;
    const Vec3 delta = player - facility.position;
    const float approachDistance = FacilityApproachDistance(facility, delta, distance);
    if (!floor && distance > approachDistance)
    {
        approach = facility.position + delta * (approachDistance / distance);
    }
    return ClearSegment(player, approach);
}

void FirstLevel::DismantleFacility(World& world, const std::string& target)
{
    const auto facility = std::find_if(home.facilities.begin(), home.facilities.end(),
                                       [&](const HomeFacility& item)
                                       {
                                           return item.ActorName(seed) == target;
                                       });
    if (facility == home.facilities.end() || !world.ActorActive(target) ||
        !CanDismantleFacility(*facility, world.player))
    {
        return;
    }

    const auto kit = facility->kind == FacilityKind::Decoration ? facility->decoration
                     : facility->kind == FacilityKind::Storage  ? ResourceItem::StorageKit
                     : facility->kind == FacilityKind::Cooking  ? ResourceItem::CookingKit
                     : facility->kind == FacilityKind::Garden   ? ResourceItem::GardenKit
                     : facility->kind == FacilityKind::Campfire ? ResourceItem::CampfireKit
                                                               : ResourceItem::DryingRackKit;
    Inventory contents = facility->storage;
    const bool dryingReady = facility->kind == FacilityKind::DryingRack && world.elapsed >= facility->readyAt;
    if (!contents.Add(kit, 1) ||
        (facility->flower != ResourceItem::Count && !contents.Add(facility->flower, 1)) ||
        (facility->clayPot && !contents.Add(ResourceItem::ClayPot, 1)) ||
        (facility->crop != ResourceItem::Count &&
         !(dryingReady ? contents.AddDried(facility->crop) : contents.Add(facility->crop, 1))) ||
        !StoreOverflow(std::move(contents), world.player))
    {
        Notify("철거할 물품을 내려놓을 수 없습니다. 바닥 물품을 회수한 뒤 다시 시도하세요.");
        return;
    }

    const bool floor = IsFloorDecor(facility->decoration);
    if (openStorage == facility->id)
    {
        openStorage = 0;
    }
    if (const auto* actor = world.scene.Find(target))
    {
        world.scene.Destroy(actor->Id(), false);
    }
    harvestSoundPosition = facility->position;
    home.facilities.erase(facility);
    inventory.WearTool(floor ? ResourceItem::Stone : ResourceItem::Wood);
    pendingHarvestSound = floor ? HarvestSound::StoneBreak : HarvestSound::WoodSplit;
    Notify("철거 완료 · 발밑의 물품을 R로 회수하세요.");
    Profiler::Add(PerfCounter::NeckHits);
}

void FirstLevel::ResolveNeckHit(World& world, Vec3 head, NeckAction action)
{
    CpuScope scope(CpuMetric::Interaction);
    if (action == NeckAction::Gather)
    {
        if (world.neckAction.Target().compare(0, 5, "home/") == 0)
        {
            DismantleFacility(world, world.neckAction.Target());
            return;
        }
        bool treeTarget = false;
        for (size_t i = 0; i < resources.size(); ++i)
        {
            treeTarget = treeTarget || (resources[i].Item() == ResourceItem::Wood &&
                                        world.neckAction.Target() == "resource/" + std::to_string(i));
        }
        for (const auto& chunk : infiniteWorld.Chunks())
        {
            for (const auto& resource : chunk.second.resources)
            {
                treeTarget = treeTarget || (resource.harvest.Item() == ResourceItem::Wood &&
                                            resource.id == world.neckAction.Target());
            }
        }
        if (treeTarget && std::count_if(loot.begin(),
                                        loot.end(),
                                        [](const LootBag& bag)
                                        {
                                            return bag.harvestDrop;
                                        }) +
                                  RollTreeHarvestRewards(seed, world.neckAction.Target(), Terrain() == WorldTerrain::CampsiteOnly).DropCount() >
                              256)
        {
            Notify("바닥에 남은 나뭇가지·수지를 먼저 회수하세요. 나무는 소비하지 않았습니다.");
            return;
        }
    }
    if (welcomeActive && !welcomeComplete && action == NeckAction::Gather)
    {
        const auto& target = world.neckAction.Target();
        const bool resinTarget = target == "resin" && !welcomeResin;
        const bool stoneTarget = target == "stone" && !welcomeStone;
        const Vec3 position = resinTarget ? welcomeResinPosition : welcomeStonePosition;
        if ((resinTarget || stoneTarget) && world.ActorActive(target) &&
            NeckActionComponent::Overlaps(head, position + Vec3{0, .7f, 0}) &&
            ClearSegment(world.player, position))
        {
            if (resinTarget)
                welcomeResin = true;
            if (stoneTarget)
                welcomeStone = true;
            SyncWelcome(world);
            happyVisual = .9f;
            harvestSoundPosition = resinTarget ? welcomeResinPosition : welcomeStonePosition;
            pendingHarvestSound = HarvestSound::Gather;
            Profiler::Add(PerfCounter::NeckHits);
            Notify(resinTarget ? "호박 수지 획득! 가방 자원과 별개인 의뢰 재료입니다."
                               : "햇돌 획득! 두 재료를 모으면 브루노에게 R로 전달하세요.");
            return;
        }
    }
    if (const auto* enemy = infiniteWorld.FindHuman(world.neckAction.Target()))
    {
        if (infiniteWorld.HitHuman(world.neckAction.Target(),
                                   world.player,
                                   head,
                                   world.neckAction.StrikeId(),
                                   stats.Attack(),
                                   stats,
                                   world.scene,
                                   inventory.Equipped(ResourceItem::VenomSpear)))
        {
            if (enemy->health == 0 && enemy->role == HumanRole::Hunter)
            {
                DropMonsterReward(enemy->species, enemy->position);
                Notify("몬스터 처치 · R로 전리품 줍기");
            }
            else
            {
                Notify("타격 적중");
            }
        }
        return;
    }
    if (world.neckAction.Target().compare(0, 7, "stream/") == 0)
    {
        int reward = 2;
        bool woodReward = false;
        ResourceItem struckItem = ResourceItem::Count;
        const auto* actor = world.scene.Find(world.neckAction.Target());
        const Vec3 soundPosition = actor ? world.scene.WorldPosition(actor->Id()) : head;
        auto result = infiniteWorld.Harvest(world.neckAction.Target(),
                                            world.player,
                                            head,
                                            world.neckAction.StrikeId(),
                                            stats.Attack(),
                                            stats,
                                            inventory,
                                            world.scene,
                                            true,
                                            &struckItem,
                                            world.elapsed);
        if (result == HarvestResult::Damaged || result == HarvestResult::Collected)
        {
            harvestSoundPosition = soundPosition;
            pendingHarvestSound = SoundForHarvest(struckItem, result);
        }
        if (result == HarvestResult::Collected)
        {
            happyVisual = .9f;
            for (const auto& chunk : infiniteWorld.Chunks())
            {
                for (const auto& resource : chunk.second.resources)
                {
                    if (resource.id == world.neckAction.Target())
                    {
                        reward = resource.harvest.RewardCount();
                        if (resource.harvest.Item() == ResourceItem::Wood)
                        {
                            woodReward = true;
                            DropTreeMaterials(world.player, resource.id);
                        }
                        else
                        {
                            intro.Gathered(resource.harvest.Item(), reward);
                            RecordBaseTutorialHarvest(resource.harvest.Item(), resource.harvest.position);
                        }
                    }
                }
            }
            Notify((woodReward ? "목재 " + std::to_string(reward) + "개 바닥 드롭 · R 회수"
                               : "자원 +" + std::to_string(reward)) + " (Tab 가방)");
        }
        else if (result == HarvestResult::Damaged)
            Notify("자원 내구도가 감소했습니다. 다시 클릭해 채집하세요.");
        else if (result == HarvestResult::InventoryFull)
            Notify("해당 자원의 보관 한도에 도달했습니다.");
        else if (result == HarvestResult::ToolRequired)
            Notify("바위는 곡괭이, 목재 나무는 도끼가 필요합니다. Tab에서 도구 슬롯을 선택하세요.");
        return;
    }
    for (size_t i = 0; i < resources.size(); ++i)
    {
        std::string name = "resource/" + std::to_string(i);
        auto& resource = resources[i];
        if (world.neckAction.Target() != name || !world.ActorActive(name) ||
            !CanHarvest(resource, world.player, head))
            continue;
        auto result = resource.ApplyHit(HitSource::Neck,
                                        world.neckAction.StrikeId(),
                                        head,
                                        stats.Attack(),
                                        stats,
                                        inventory,
                                        RollTreeHarvestRewards(seed, name, Terrain() == WorldTerrain::CampsiteOnly).wood,
                                        resource.Item() == ResourceItem::Wood);
        if (result == HarvestResult::Damaged || result == HarvestResult::Collected)
        {
            harvestSoundPosition = resource.position;
            pendingHarvestSound = SoundForHarvest(resource.Item(), result);
        }
        if (result == HarvestResult::Collected)
        {
            resource.ScheduleFruitRegrowth(world.elapsed, static_cast<unsigned>(world.neckAction.StrikeId() ^ seed));
            if (resource.Item() == ResourceItem::Wood)
            {
                DropTreeMaterials(world.player, name);
            }
            else
            {
                intro.Gathered(resource.Item(), resource.RewardCount());
                RecordBaseTutorialHarvest(resource.Item(), resource.position);
            }
            happyVisual = .9f;
            Notify(std::string(HarvestableObject::Name(resource.Item())) + " +" +
                   std::to_string(resource.RewardCount()) +
                   (resource.Item() == ResourceItem::Wood ? "개 바닥 드롭 · R 회수" : "개 획득"));
        }
        else if (result == HarvestResult::Damaged)
            Notify(std::string(HarvestableObject::Name(resource.Item())) + " 내구도 " +
                   std::to_string(resource.Durability()));
        else if (result == HarvestResult::InventoryFull)
            Notify("해당 자원의 보관 한도에 도달했습니다.");
        else if (result == HarvestResult::ToolRequired)
            Notify("자원에 맞는 도구를 선택해 주세요.");
        return;
    }
    if (action == NeckAction::Attack)
    {
        Attack(world, head);
        return;
    }
    if (!errandActive)
        return;
    for (size_t i = 0; i < herbSites.size(); ++i)
    {
        if (!world.neckAction.Target().empty() && world.neckAction.Target() != "herb/" + std::to_string(i))
            continue;
        if (!herbsCollected[i] && world.ActorActive("herb/" + std::to_string(i)) &&
            NeckActionComponent::Overlaps(head, herbSites[i] + Vec3{0, .7f, 0}) &&
            ClearSegment(world.player, herbSites[i]))
        {
            herbsCollected[i] = true;
            harvestSoundPosition = herbSites[i];
            pendingHarvestSound = HarvestSound::Gather;
            happyVisual = .9f;
            Profiler::Add(PerfCounter::NeckHits);
            Notify("손으로 약초를 모았어요. 피프에게 가져다주세요.");
        }
    }
}

void FirstLevel::SyncBoss(World& world) const
{
    const Vec3 home = GrizzlyBoss::Home(seed);
    const auto coordinate = InfiniteWorldManager::Coordinate(home);
    const std::string chunkId = "stream/" + std::to_string(seed) + "/" + std::to_string(coordinate.x) + "/" +
                                std::to_string(coordinate.z);
    const auto* parent = world.scene.Find(chunkId);
    if (!parent)
    {
        return;
    }
    const ActorId owner = parent->Id();
    const std::string id = GrizzlyBoss::Id(seed);
    if (world.scene.WasDestroyed(id) || world.scene.WasDestroyed(id + "/den"))
    {
        if (auto* warning = world.scene.Find(id + "/warning"))
        {
            warning->SetActive(false);
        }
        return;
    }
    auto& marker = world.scene.Ensure(id + "/den", owner);
    world.scene.SetWorldPosition(marker.Id(), home);
    auto& body = world.scene.Ensure(id, owner);
    world.scene.SetWorldPosition(body.Id(), grizzly.position);
    body.SetActive(grizzly.Active() || grizzly.deathVisualRemaining > 0);
    if (!world.scene.WasDestroyed(id + "/warning"))
    {
        auto& warning = world.scene.Ensure(id + "/warning", owner);
        world.scene.SetWorldPosition(warning.Id(), grizzly.ImpactCenter());
        warning.SetActive(grizzly.stage == GrizzlyStage::Windup || grizzly.stage == GrizzlyStage::Strike);
    }
    // No extra collider: damage/hit volumes are explicit, and cannot block streaming corridors.
}

bool FirstLevel::InteractBoss(World& world)
{
    const Vec3 home = GrizzlyBoss::Home(seed);
    const auto* den = world.scene.Find(GrizzlyBoss::Id(seed) + "/den");
    if (intro.Active() || stats.health <= 0 || world.scene.WasDestroyed(GrizzlyBoss::Id(seed)) ||
        world.scene.WasDestroyed(GrizzlyBoss::Id(seed) + "/warning") || !den ||
        !world.scene.IsActive(den->Id()) || Distance(world.player, home) > 4 ||
        !ClearSegment(world.player, home))
    {
        return false;
    }
    if (grizzly.progress == 2)
    {
        if (inventory.Add(ResourceItem::WinterFur, 3))
        {
            grizzly.progress = 3;
            RecordMonitorEvent("combat-event", "거대 그리즐리", "굴 보상 수령 · 거수의 겨울털 ×3");
            Notify("거수의 겨울털 3개 획득. 강화 장비 제작은 후속 단계입니다.");
        }
        else
        {
            Notify("가방 공간이 부족합니다. 보상은 굴 표식에 보관되며 다시 R로 받을 수 있습니다.");
        }
        return true;
    }
    if (grizzly.progress == 3 || grizzly.Active())
    {
        Notify(grizzly.Active() ? "전투 중입니다. 공격 전조를 보고 피하세요."
                                : "겨울잠 굴 · 격파 및 보상 수령 완료");
        return true;
    }
    grizzly.progress = 1;
    if (TimeWeatherManager::Instance().State().season != Season::Winter)
    {
        grizzly.confirmation = false;
        Notify("겨울잠 굴의 흔적입니다. 겨울에 돌아와 동면을 방해하면 거대 그리즐리가 등장합니다.");
        return true;
    }
    if (!grizzly.confirmation)
    {
        grizzly.confirmation = true;
        Notify("겨울잠을 방해하시겠습니까? R를 다시 누르면 전투 시작 · 멀어지면 취소");
        return true;
    }
    if (grizzly.Start(seed, true, infiniteWorld.Loaded(home), world.player))
    {
        world.neckAction.Reset();
        Notify("겨울잠을 방해받은 거대 그리즐리! 전장 밖으로 물러나면 전투가 초기화됩니다.");
        SyncBoss(world);
    }
    return true;
}

void FirstLevel::UpdateBoss(World& world, float seconds)
{
    CpuScope scope(CpuMetric::BossUpdate);
    const Vec3 home = GrizzlyBoss::Home(seed);
    const auto* den = world.scene.Find(GrizzlyBoss::Id(seed) + "/den");
    const bool loaded = infiniteWorld.Loaded(home) && den && world.scene.IsActive(den->Id()) &&
                        !world.scene.WasDestroyed(GrizzlyBoss::Id(seed)) &&
                        !world.scene.WasDestroyed(GrizzlyBoss::Id(seed) + "/warning");
    if (Distance(world.player, home) > 4)
    {
        grizzly.confirmation = false;
    }
    const int requested = grizzly.Update(seconds,
                                         seed,
                                         world.player,
                                         stats.health > 0,
                                         TimeWeatherManager::Instance().State().season == Season::Winter,
                                         loaded,
                                         [&](Vec3 point)
                                         {
                                             return CanWalk(point);
                                         });
    Profiler::Set(PerfCounter::BossActive, grizzly.Active() ? 1 : 0);
    if (requested > 0)
    {
        Profiler::Add(PerfCounter::BossImpacts);
        if (invulnerability <= 0 && ClearSegment(grizzly.ImpactCenter(), world.player))
        {
            const int attack = MonsterDamageForTime(requested, TimeWeatherManager::Instance().State().isNight);
            stats.health = std::max(0, stats.health - std::max(1, attack - Defense()));
            playerHitSoundPending = true;
            invulnerability = .55f;
            hurtVisual = .25f;
            surpriseVisual = .8f;
        }
    }
    SyncBoss(world);
}

void FirstLevel::Attack(World& world, Vec3 head)
{
    CpuScope scope(CpuMetric::Combat);
    const auto bossId = GrizzlyBoss::Id(seed);
    if (grizzly.Active() && world.ActorActive(bossId) &&
        (world.neckAction.Target().empty() || world.neckAction.Target() == bossId) &&
        NeckActionComponent::Overlaps(head, grizzly.position + Vec3{0, 1.3f + grizzly.jumpHeight, 0}) &&
        ClearSegment(world.player, grizzly.position))
    {
        if (grizzly.Hit(stats.Attack(), world.neckAction.StrikeId()))
        {
            Profiler::Add(PerfCounter::NeckHits);
            if (grizzly.progress == 2)
            {
                RecordMonitorEvent("combat-event", "거대 그리즐리", "격파 · 굴 표식에서 보상 수령 가능");
            }
            Notify(grizzly.progress == 2 ? "거대 그리즐리 격파! 굴 표식에서 R로 보상을 회수하세요."
                   : grizzly.stage == GrizzlyStage::Transition
                       ? "분노의 포효! 2페이즈 시작 · 거리를 벌리세요."
                       : "거대 그리즐리에게 타격 적중");
        }
        return;
    }
    if (!guardActive)
        return;

    attackVisual = 0;

    size_t enemyIndex = 0;
    for (auto& enemy : enemies)
    {
        std::string name = "monster/" + std::to_string(enemyIndex++);
        if ((!world.neckAction.Target().empty() && world.neckAction.Target() != name) ||
            !world.ActorActive(name))
            continue;
        if (enemy.health <= 0)
            continue;

        if (!NeckActionComponent::Overlaps(head, enemy.actor.position + Vec3{0, 1.3f, 0}))
            continue;
        if (!ClearSegment(world.player, enemy.actor.position))
            continue;

        Profiler::Add(PerfCounter::NeckHits);
        int damage = std::max(1, stats.Attack() - enemy.level);
        enemy.health = std::max(0, enemy.health - damage);
        enemy.hitFlash = HumanNPC::HitStunSeconds;
        enemy.attackCooldown = 0.f;
        Notify("적에게 " + std::to_string(damage) + " 피해");
        if (enemy.health != 0)
        {
            if (inventory.Equipped(ResourceItem::VenomSpear))
            {
                enemy.venom.Apply();
            }
            continue;
        }

        DefeatLevelEnemy(enemy);
    }
}

void FirstLevel::DefeatLevelEnemy(LevelEnemy& enemy)
{
    enemy.beeDeathRemaining = HumanNPC::BeeDeathSeconds;
    ++stats.kills;
    LootBag bag;
    bag.instance = nextLootInstance++;
    bag.position = enemy.actor.position;
    for (Vec3 offset : {Vec3{.65f, 0, 0}, Vec3{-.65f, 0, 0}, Vec3{0, 0, .65f}, Vec3{0, 0, -.65f}})
    {
        const Vec3 site = enemy.actor.position + offset;
        if (CanWalk(site) && ClearSegment(enemy.actor.position, site))
        {
            bag.position = site;
            break;
        }
    }
    bag.gold = 3 + enemy.level;
    bag.charms = stats.kills % 3 == 0 ? 1 : 0;
    loot.push_back(std::move(bag));
    DropMonsterReward(MonsterSpecies::Bee, enemy.actor.position);
    Notify("처치! R로 전리품 줍기");
}

void FirstLevel::DropMonsterReward(MonsterSpecies species, Vec3 position)
{
    const auto item = species == MonsterSpecies::Bee       ? ResourceItem::HoneyDrop
                      : species == MonsterSpecies::Scorpion ? ResourceItem::VenomSac
                                                            : ResourceItem::PillbugShell;
    LootBag drop;
    drop.instance = nextLootInstance++;
    drop.position = {position.x, 0, position.z};
    drop.gold = drop.potions = drop.charms = 0;
    drop.harvestDrop = true;
    drop.remainingTime = 0;
    drop.contents.Add(item, 1);
    loot.push_back(std::move(drop));
    const char* name = species == MonsterSpecies::Bee ? "벌"
                       : species == MonsterSpecies::Scorpion ? "전갈" : "콩벌레";
    RecordMonitorEvent("combat-event", name,
                       "처치 · 바닥 보상 " + std::string(HarvestableObject::Name(item)) + " ×1");
}

void FirstLevel::BeginDeath(World& world)
{
    if (deathTimer > 0 || stats.health > 0)
    {
        return;
    }

    dialogueResident = -1;
    dialogueVisitor.clear();
    CpuScope scope(CpuMetric::Interaction);
    stats.health = 0;
    grizzly.Reset(seed);
    LootBag bag;
    bag.position = world.player;
    bag.showDeathMarker = true;
    bag.deathDrop = true;
    bag.remainingTime = 0;
    bag.gold = stats.gold;
    bag.potions = stats.potions;
    bag.charms = stats.charms;
    bag.contents = inventory.TakeAll();
    if (!bag.Empty())
    {
        bag.instance = nextLootInstance++;
        loot.push_back(std::move(bag));
    }
    stats.gold = stats.potions = stats.charms = 0;
    deathTimer = 2;
    happyVisual = 0;
    surpriseVisual = 0;
    humanInteractionTarget.clear();
    craftingOpen = craftingCatalog = false;
    baseShopOpen = false;
    world.journal = false;
    openStorage = 0;
    pendingPlacement = ResourceItem::Count;
    movingFurniture = 0;
    cookingConfirmation = 0;
    world.giraffe.Cancel();
    world.neckAction.Reset();
    Notify("쓰러졌습니다. 물품은 사망 위치에 남습니다. 돌아가 R로 회수하세요.");
    noticeTimer = 8;
}

void FirstLevel::RemoveExpiredLoot()
{
    loot.erase(std::remove_if(loot.begin(),
                              loot.end(),
                              [](const LootBag& bag)
                              {
                                  return bag.Empty() ||
                                         (!bag.deathDrop && !bag.harvestDrop && bag.remainingTime <= 0);
                              }),
               loot.end());
}

void FirstLevel::DropTreeMaterials(Vec3 position, const std::string& resourceId)
{
    const auto rewards = RollTreeHarvestRewards(seed, resourceId, Terrain() == WorldTerrain::CampsiteOnly);
    // One shared loot container per item keeps the 3D model and remaining count unambiguous.
    for (auto item : {ResourceItem::Wood, ResourceItem::Twig, ResourceItem::Resin})
    {
        const int amount = item == ResourceItem::Wood   ? rewards.wood
                           : item == ResourceItem::Twig ? int(rewards.twig)
                                                        : int(rewards.resin);
        if (amount == 0)
        {
            continue;
        }
        LootBag drop;
        drop.instance = nextLootInstance++;
        drop.position = {position.x + (item == ResourceItem::Wood   ? 0.f
                                       : item == ResourceItem::Twig ? -.5f
                                                                    : .5f),
                         0,
                         position.z};
        if (!CanWalk(drop.position))
        {
            drop.position = position;
            drop.position.y = 0;
        }
        drop.gold = drop.potions = drop.charms = 0;
        drop.harvestDrop = true;
        drop.remainingTime = 0;
        drop.contents.Add(item, amount);
        loot.push_back(std::move(drop));
    }
}

bool FirstLevel::StoreOverflow(Inventory contents, Vec3 position)
{
    if (contents.Empty())
        return true;
    if (loot.size() >= 10000)
        return false;
    LootBag bag;
    bag.instance = nextLootInstance++;
    bag.position = {position.x, 0, position.z};
    bag.gold = bag.potions = bag.charms = 0;
    bag.deathDrop = true;
    bag.remainingTime = 0;
    bag.contents = std::move(contents);
    loot.push_back(std::move(bag));
    return true;
}

bool FirstLevel::RecoverLoot(World& world)
{
    CpuScope scope(CpuMetric::Interaction);
    bool nearby = false, recovered = false, remaining = false, deathDrop = false, harvestDrop = false;
    Vec3 pickupPoint;
    float closestPickup = 3.f;
    for (auto& bag : loot)
    {
        const auto* actor = world.scene.Find("loot/" + std::to_string(bag.instance));
        if (!actor || !world.scene.IsActive(actor->Id()) || Distance(world.player, bag.position) > 2.5f ||
            !ClearSegment(world.player, bag.position))
        {
            continue;
        }
        nearby = true;
        bool bagRecovered = false;
        if (bag.deathDrop || bag.harvestDrop)
        {
            deathDrop = deathDrop || bag.deathDrop;
            harvestDrop = harvestDrop || bag.harvestDrop;
            bag.contents.SetFreshnessContext(world.elapsed,
                                             TimeWeatherManager::Instance().Settings().secondsPerDay);
            for (int i = 0; i < Inventory::Capacity; ++i)
            {
                const int beforeWood = inventory.Count(ResourceItem::Wood);
                bagRecovered = bag.contents.TransferSlotTo(i, inventory) || bagRecovered;
                if (bag.harvestDrop)
                {
                    const int wood = inventory.Count(ResourceItem::Wood) - beforeWood;
                    intro.Gathered(ResourceItem::Wood, wood);
                    if (wood > 0)
                    {
                        RecordBaseTutorialHarvest(ResourceItem::Wood, bag.position);
                    }
                }
            }
            const auto retrieve = [&](int& target, int& source, int maximum)
            {
                const int moved = std::min(source, std::max(0, maximum - target));
                target += moved;
                source -= moved;
                bagRecovered = bagRecovered || moved > 0;
            };
            retrieve(stats.gold, bag.gold, 1000000000);
            retrieve(stats.potions, bag.potions, 1000000);
            retrieve(stats.charms, bag.charms, 1000000);
            remaining = remaining || !bag.Empty();
        }
        else
        {
            const int gold = std::min(bag.gold, std::max(0, 1000000 - stats.gold));
            const int potions = std::min(bag.potions, std::max(0, 99 - stats.potions));
            const int charms = std::min(bag.charms, std::max(0, 5 - stats.charms));
            stats.gold += gold;
            stats.potions += potions;
            stats.charms += charms;
            bag.remainingTime = 0;
            bagRecovered = gold > 0 || potions > 0 || charms > 0;
        }
        if (bagRecovered)
        {
            recovered = true;
            const float distance = Distance(world.player, bag.position);
            if (distance < closestPickup)
            {
                closestPickup = distance;
                pickupPoint = bag.position;
            }
        }
    }
    if (recovered && !world.neckAction.Busy() && stats.health > 0)
    {
        const Vec3 direction = pickupPoint - world.player;
        if (closestPickup > .05f)
        {
            world.yaw = std::atan2(direction.x, direction.z);
        }
        world.giraffe.Cancel();
        pickupVisual = PickupSeconds;
    }
    if (nearby)
    {
        Notify(harvestDrop ? (remaining ? "가방 공간이 부족합니다. 남은 드롭은 바닥에 남습니다."
                                        : "바닥에 떨어진 아이템을 주웠습니다.")
               : deathDrop
                   ? (remaining ? (recovered ? "일부 회수했습니다. 남은 물품은 바닥 가방에 보관됩니다."
                                             : "가방 공간이 부족합니다. 바닥 물품은 그대로 남습니다.")
                                : "바닥 물품을 모두 회수했습니다. 장비는 다시 착용하세요.")
                   : "전리품 획득! 부적은 자동 적용됩니다. Tab으로 확인하세요.");
    }
    RemoveExpiredLoot();
    return nearby;
}

void FirstLevel::UpdateEnemies(World& world, float dt)
{
    CpuScope scope(CpuMetric::Enemies);
    if (!guardActive)
        return;

    size_t enemyIndex = 0;
    for (auto& enemy : enemies)
    {
        enemy.beeDeathRemaining = std::max(0.f, enemy.beeDeathRemaining - dt);
        if (!world.ActorActive("monster/" + std::to_string(enemyIndex++)))
            continue;
        enemy.hitFlash = std::max(0.f, enemy.hitFlash - dt);
        const float previousCooldown = enemy.attackCooldown;
        enemy.attackCooldown = std::max(0.f, enemy.attackCooldown - dt);
        const float remainingCooldown = enemy.attackCooldown;
        if (enemy.health <= 0)
        {
            continue;
        }
        if (enemy.venom.remaining > 0)
        {
            enemy.health = std::max(0, enemy.health - enemy.venom.Tick(dt));
            if (enemy.health == 0)
            {
                DefeatLevelEnemy(enemy);
                continue;
            }
        }

        if (enemy.hitFlash > 0.f)
        {
            continue;
        }

        float distance = Distance(world.player, enemy.actor.position);
        int playerCell = CellIndex(world.player);
        bool chase = distance < 15.f && playerCell >= 0 && layers[playerCell] != WorldLayer::Village;
        Vec3 goal = chase ? world.player : enemy.actor.home;
        enemy.routeTimer -= dt;
        if (enemy.routeTimer <= 0 || Distance(enemy.actor.position, enemy.nextWaypoint) < .12f)
        {
            enemy.nextWaypoint = NextStep(enemy.actor.position, goal);
            enemy.routeTimer = .4f;
        }

        if (previousCooldown <= HumanNPC::BeeRecoveryEnd &&
            (!chase || distance > 1.5f) && Distance(goal, enemy.actor.position) > .15f)
        {
            Vec3 direction = enemy.nextWaypoint - enemy.actor.position;
            float length = Distance(direction, {});
            if (length > .001f)
            {
                Vec3 next =
                    enemy.actor.position + direction * (std::min(length, enemy.actor.speed * dt) / length);
                int nextCell = CellIndex(next);
                if (nextCell >= 0 && layers[nextCell] != WorldLayer::Village &&
                    ClearSegment(enemy.actor.position, next))
                {
                    enemy.actor.animationPhase += Distance(next, enemy.actor.position) * 4.f;
                    enemy.actor.position = next;
                    enemy.actor.yaw = std::atan2(direction.x, direction.z);
                }
            }
        }

        if (chase && distance < 1.9f && remainingCooldown <= HumanNPC::BeeRecoveryEnd &&
            ClearSegment(enemy.actor.position, world.player))
        {
            enemy.attackCooldown = HumanNPC::BeeWindupStart;
            const Vec3 facing = world.player - enemy.actor.position;
            enemy.actor.yaw = std::atan2(facing.x, facing.z);
        }
        if (previousCooldown > HumanNPC::BeeImpact && remainingCooldown <= HumanNPC::BeeImpact &&
            chase && invulnerability <= 0 && Distance(world.player, enemy.actor.position) <= 2.15f &&
            ClearSegment(enemy.actor.position, world.player))
        {
            const int attack = MonsterDamageForTime(8 + enemy.level * 2,
                                                    TimeWeatherManager::Instance().State().isNight);
            stats.health = std::max(0, stats.health - std::max(1, attack - Defense()));
            playerHitSoundPending = true;
            invulnerability = .55f;
            hurtVisual = .25f;
            surpriseVisual = .8f;
            if (stats.health == 0)
            {
                BeginDeath(world);
                break;
            }
        }
    }
}

bool FirstLevel::DropInventorySlot(World& world, int index, Vec3 target)
{
    CpuScope scope(CpuMetric::Interaction);
    if (loot.size() >= 256 || !std::isfinite(target.x) || !std::isfinite(target.z))
    {
        return false;
    }
    Vec3 offset = target - world.player;
    offset.y = 0;
    const float distance = Distance(offset, {});
    if (distance > 2)
    {
        offset = offset * (2.f / distance);
    }
    target = world.player + offset;
    target.y = 0;
    if (!CanWalk(target) || !ClearSegment(world.player, target))
    {
        return false;
    }
    Inventory contents;
    if (!inventory.ExtractSlot(index, contents))
    {
        return false;
    }
    // Reuse the persistent, arbitrary-item recovery container and its existing save records.
    StoreOverflow(std::move(contents), target);
    pendingPlacement = ResourceItem::Count;
    world.giraffe.Cancel();
    world.neckAction.Reset();
    return true;
}

void FirstLevel::HandleInventoryDrag(World& world, Input& input)
{
    const bool cancel = input.pointerCancelled || input.pressed[27] || input.pressed['\t'] ||
                        input.pressed['c'] || input.pressed['j'] || openStorage || notebookOpen ||
                        cookingConfirmation || !humanInteractionTarget.empty() || intro.speaking;
    if (cancel)
    {
        dragSlot = -1;
        return;
    }
    if (dragSlot < 0 && input.moveClicked && input.pointerValid && (input.leftHeld || input.leftReleased))
    {
        int cell = InventoryBarLayout::Hit(input.clickUIX, input.clickUIY);
        if (cell < 0 && world.journal)
        {
            cell = InventoryBarLayout::Hit(input.clickUIX,
                                           input.clickUIY,
                                           true,
                                           inventory.OrdinaryCapacity() > 7);
        }
        const int index = cell >= 0 ? InventoryBarLayout::ItemIndex(cell) : -1;
        if (inventory.At(index).count > 0)
        {
            dragSlot = index;
            dragOriginal = inventory.At(index);
            dragStartX = input.clickUIX;
            dragStartY = input.clickUIY;
            world.giraffe.Cancel();
        }
    }
    if (dragSlot < 0)
    {
        return;
    }
    input.moveClicked = false;
    dragUIX = input.pointerUIX;
    dragUIY = input.pointerUIY;
    if (!input.leftHeld && !input.leftReleased)
    {
        dragSlot = -1;
        return;
    }
    if (!input.leftReleased)
    {
        return;
    }
    const int source = dragSlot;
    dragSlot = -1;
    if (!input.pointerValid || inventory.At(source).item != dragOriginal.item ||
        inventory.At(source).count != dragOriginal.count)
    {
        return;
    }
    const float dx = dragUIX - dragStartX;
    const float dy = dragUIY - dragStartY;
    if (dx * dx + dy * dy < 64)
    {
        // A short press remains the existing select/equip action.
        input.moveClicked = true;
        input.clickUIX = dragStartX;
        input.clickUIY = dragStartY;
        return;
    }
    const auto inside = [&](int x, int y, int w, int h)
    {
        return InventoryUILayout::Contains(dragUIX, dragUIY, x, y, w, h);
    };
    const bool overUI =
        InventoryBarLayout::BarBounds().Contains(dragUIX, dragUIY) || inside(650, 0, 630, 181) ||
        inside(1020, 181, 260, 99) ||
        (CanUseHomeButton(world) &&
         inside(InventoryUILayout::ReturnLeft, InventoryUILayout::ReturnTop,
                InventoryUILayout::ReturnSize, InventoryUILayout::ReturnSize)) ||
        (!world.journal && !world.paused && !openStorage &&
         inside(InventoryUILayout::CatalogButtonLeft,
                InventoryUILayout::CraftPageTop,
                InventoryUILayout::CatalogButtonWidth,
                InventoryUILayout::CraftPageHeight)) ||
        (world.journal &&
         InventoryBarLayout::PanelBounds(inventory.OrdinaryCapacity() > 7).Contains(dragUIX, dragUIY)) ||
        (craftingOpen && (craftingCatalog ? inside(InventoryUILayout::CatalogLeft,
                                                   InventoryUILayout::CatalogTop,
                                                   InventoryUILayout::CatalogWidth,
                                                   InventoryUILayout::CatalogHeight)
                                          : inside(InventoryUILayout::DetailLeft,
                                                   InventoryUILayout::DetailTop,
                                                   InventoryUILayout::DetailWidth,
                                                   InventoryUILayout::DetailHeight)));
    if (!overUI && !TryGiftToResident(world, source, input.cursorWorld))
    {
        Notify(DropInventorySlot(world, source, input.cursorWorld)
                   ? "아이템 묶음을 바닥에 내려놓았습니다. 가까이에서 R로 회수하세요."
                   : "이곳에는 내려놓을 수 없습니다. 아이템은 가방에 유지됩니다.");
    }
}

void FirstLevel::HandleBaseShopInput(World& world, Input& input)
{
    if (!InBaseCamp(world.player) || input.pressed[27] || input.pressed['c'])
    {
        baseShopOpen = false;
    }
    else if (input.moveClicked && input.pointerValid)
    {
        const auto inside = [&](int left, int top, int width, int height)
        {
            return InventoryUILayout::Contains(input.clickUIX, input.clickUIY, left, top, width, height);
        };
        const auto buyAt = [&](int top)
        {
            return inside(InventoryUILayout::ShopBuyLeft, top,
                          InventoryUILayout::ShopBuyWidth, InventoryUILayout::ShopBuyHeight);
        };
        const auto pay = [](Inventory& bag, const BaseShopCost& cost)
        {
            for (const auto& ingredient : cost)
            {
                if (ingredient.count > 0 && !bag.Remove(ingredient.item, ingredient.count))
                {
                    return false;
                }
            }
            return true;
        };
        if (!inside(InventoryUILayout::CatalogLeft, InventoryUILayout::CatalogTop,
                    InventoryUILayout::CatalogWidth, InventoryUILayout::CatalogHeight))
        {
            baseShopOpen = false;
        }
        else if (buyAt(InventoryUILayout::ShopExpandTop))
        {
            const auto* cost = BaseExpansionCost();
            Inventory next = inventory;
            if (!cost)
            {
                Notify("거점이 최대 크기로 확장되었습니다.");
            }
            else if (!pay(next, *cost))
            {
                Notify("거점을 확장할 재료가 부족합니다.");
            }
            else
            {
                inventory = next;
                ++baseExpansion;
                Notify("거점 부지가 넓어졌습니다.");
            }
        }
        else
        {
            for (int category = 0; category < InventoryUILayout::ShopTabCount; ++category)
            {
                const int left = InventoryUILayout::ShopTabLeft + category * InventoryUILayout::ShopTabWidth;
                if (inside(left, InventoryUILayout::ShopTabTop, InventoryUILayout::ShopTabWidth - 6,
                           InventoryUILayout::ShopTabHeight))
                {
                    baseShopCategory = category;
                }
            }
            const auto& items = BaseShopItems(baseShopCategory);
            for (size_t index = 0; index < items.size(); ++index)
            {
                if (items[index].kit == ResourceItem::Count ||
                    !buyAt(InventoryUILayout::ShopItemTop + static_cast<int>(index) * InventoryUILayout::ShopItemStep))
                {
                    continue;
                }
                const auto& item = items[index];
                Inventory next = inventory;
                if (!pay(next, item.cost))
                {
                    Notify("교환할 재료가 부족합니다.");
                }
                else if (!next.Add(item.kit, 1))
                {
                    Notify("가방에 빈 칸을 만든 뒤 다시 구매하세요.");
                }
                else
                {
                    inventory = next;
                    itemMadeSoundPending = true;
                    Notify("구매 완료 · 인벤토리에서 선택한 뒤 바닥에 설치하세요.");
                }
                break;
            }
        }
    }

    world.giraffe.Cancel();
    input.Clear();
}

ResourceItem FirstLevel::PlacementItem() const
{
    const auto* furniture = movingFurniture ? home.Find(movingFurniture) : nullptr;
    return furniture ? furniture->decoration : pendingPlacement;
}

bool FirstLevel::HandleFurnitureMove(World& world, Input& input)
{
    if (!movingFurniture)
    {
        if (!input.pressed['m'] || IsFacilityKit(pendingPlacement) || !CanUseHomeButton(world) ||
            !InBaseCamp(world.player) || craftingOpen || notebookOpen || dragSlot >= 0)
        {
            return false;
        }
        const auto* furniture = FindInteractionFacility(world, false, true);
        if (!furniture)
        {
            return false;
        }
        movingFurniture = furniture->id;
        placementQuarterTurns = furniture->quarterTurns;
        world.giraffe.Cancel();
        world.neckAction.Reset();
        Notify("가구 이동 · R 회전 / 클릭 배치 / ESC 취소");
    }

    auto* furniture = home.Find(movingFurniture);
    if (!furniture || !CanUseHomeButton(world) || !InBaseCamp(world.player) || input.pressed[27] ||
        input.pointerCancelled)
    {
        movingFurniture = 0;
        placementValid = false;
        Notify("가구 이동을 취소했습니다.");
        input.Consume();
        return true;
    }

    if (input.pressed['r'] && IsRotatableDecor(furniture->decoration))
    {
        placementQuarterTurns = (placementQuarterTurns + 1) % 4;
    }
    const auto bar = InventoryBarLayout::BarBounds();
    const auto overMenu = [&](float x, float y)
    {
        return bar.Contains(x, y) ||
               InventoryUILayout::Contains(x, y, InventoryUILayout::ReturnLeft, InventoryUILayout::ReturnTop,
                                           InventoryUILayout::ReturnSize, InventoryUILayout::ReturnSize) ||
               InventoryUILayout::Contains(x, y, InventoryUILayout::CatalogButtonLeft, InventoryUILayout::CraftPageTop,
                                           InventoryUILayout::CatalogButtonWidth, InventoryUILayout::CraftPageHeight);
    };
    placementPreviewVisible = input.pointerValid && !overMenu(input.pointerUIX, input.pointerUIY);
    const Vec3 point = input.moveClicked ? input.moveTarget : input.cursorWorld;
    placementPosition = {point.x, 0.f, point.z};
    placementFailure = placementPreviewVisible
                           ? CheckFacilityPlacement(placementPosition, world.player, false, furniture->decoration,
                                                    placementQuarterTurns, furniture->id)
                           : PlacementFailure::None;
    placementValid = placementPreviewVisible && placementFailure == PlacementFailure::None;
    if (input.moveClicked && placementPreviewVisible && !overMenu(input.clickUIX, input.clickUIY))
    {
        if (placementValid)
        {
            furniture->position = placementPosition;
            furniture->quarterTurns = placementQuarterTurns;
            movingFurniture = 0;
            placementPreviewVisible = placementValid = false;
            harvestSoundPosition = placementPosition;
            pendingHarvestSound = HarvestSound::FurniturePlace;
            Notify("가구를 옮겼습니다.");
        }
        else
        {
            ReportPlacementFailure(furniture->decoration, placementPosition, placementFailure, true);
        }
    }
    input.Consume();
    return true;
}

void FirstLevel::HandleInventoryInput(World& world, Input& input)
{
    placementPreviewVisible = false;
    if (baseShopOpen)
    {
        HandleBaseShopInput(world, input);
        return;
    }
    if (HandleFurnitureMove(world, input))
    {
        return;
    }

    if (craftingOpen && craftingCatalog && input.moveClicked && input.pointerValid &&
        !InventoryUILayout::Contains(input.clickUIX, input.clickUIY, InventoryUILayout::CatalogLeft,
                                     InventoryUILayout::CatalogTop, InventoryUILayout::CatalogWidth,
                                     InventoryUILayout::CatalogHeight))
    {
        craftingOpen = false;
        selectedRecipe = -1;
        world.giraffe.Cancel();
        world.neckAction.Reset();
        input.moveClicked = false;
        return;
    }


    if (dragSlot < 0 && input.moveClicked && input.pointerValid && CanUseHomeButton(world) &&
        InventoryUILayout::Contains(input.clickUIX, input.clickUIY, InventoryUILayout::ReturnLeft,
                                    InventoryUILayout::ReturnTop, InventoryUILayout::ReturnSize,
                                    InventoryUILayout::ReturnSize))
    {
        if (InBaseCamp(world.player))
        {
            baseShopOpen = true;
            craftingOpen = false;
            notebookOpen = false;
            pendingPlacement = ResourceItem::Count;
            noticeTimer = 0;
            world.giraffe.Cancel();
            world.neckAction.Reset();
            input.Clear();
        }
        else
        {
            TravelBetweenRegions(world, false);
            input.Consume();
        }
        return;
    }

    if (ResidentInvitationPending() && !world.journal && !craftingOpen &&
        (input.pressed['1'] || input.pressed['2']))
    {
        const bool accepted = input.pressed['1'];
        input.pressed['1'] = input.pressed['2'] = false;
        ResolveResidentInvitation(world, accepted);
        return;
    }
    if (baseTutorial.ChoosingFruit() && (input.pressed['1'] || input.pressed['2']))
    {
        const int choice = input.pressed['1'] ? 1 : 2;
        input.pressed['1'] = input.pressed['2'] = false;
        if (inventory.Add(choice == 1 ? ResourceItem::Banana : ResourceItem::Coconut, 1))
        {
            baseTutorial.fruitChoice = choice;
            baseTutorial.stage = BaseTutorialStage::Meal;
            questCompleteSoundPending = true;
            Profiler::Add(PerfCounter::TutorialTransitions);
            Notify("선택한 과일을 받았습니다. 도끼와 곡괭이로 모닥불 재료를 모으세요.");
        }
        else
        {
            Notify("가방 공간을 확보한 뒤 1 또는 2를 눌러 보상을 받으세요.");
        }
        return;
    }
    HandleInventoryDrag(world, input);
    if (dragSlot >= 0)
    {
        return;
    }
    if (cookingConfirmation)
    {
        const int issuer = CookingResidentIndex();
        if (issuer < 0 || !world.ActorActive("resident/" + std::to_string(issuer)) ||
            Distance(world.player, residents[issuer].position) >= 2.5f ||
            !ClearSegment(world.player, residents[issuer].position) || input.pressed['\t'] ||
            input.pressed['c'])
        {
            cookingConfirmation = 0;
        }
        if (cookingConfirmation && input.pressed[27])
        {
            cookingConfirmation = 0;
            input.pressed[27] = false;
            input.moveClicked = false;
            Notify("소담의 의뢰 확인을 취소했습니다.");
            return;
        }
    }
    if (intro.Active() && intro.speaking)
    {
        if (input.moveClicked &&
            (input.clickUIY >= 450 || InventoryUILayout::Contains(input.clickUIX,
                                                                  input.clickUIY,
                                                                  InventoryUILayout::CatalogButtonLeft,
                                                                  InventoryUILayout::CraftPageTop,
                                                                  InventoryUILayout::CatalogButtonWidth,
                                                                  InventoryUILayout::CraftPageHeight)))
        {
            input.moveClicked = false;
        }
        return;
    }
    if (pendingPlacement != ResourceItem::Count && input.pressed[27])
    {
        pendingPlacement = ResourceItem::Count;
        input.pressed[27] = false;
        input.moveClicked = false;
        return;
    }
    if (openStorage)
    {
        auto* facility = home.Find(openStorage);
        if (!facility || Distance(world.player, facility->position) > 3.2f ||
            !world.ActorActive(facility->ActorName(seed)) || input.pressed['\t'] || input.pressed['c'])
        {
            openStorage = 0;
        }
        else if (input.pressed[27])
        {
            openStorage = 0;
            input.pressed[27] = false;
            input.moveClicked = false;
            return;
        }
        else
        {
            if (input.moveClicked && InventoryBarLayout::BarBounds().Contains(input.clickUIX, input.clickUIY))
            {
                input.moveClicked = false;
            }
            if (input.moveClicked && input.pointerValid &&
                InventoryUILayout::Contains(input.clickUIX,
                                            input.clickUIY,
                                            StorageUILayout::Left,
                                            StorageUILayout::Top,
                                            StorageUILayout::Width,
                                            StorageUILayout::Height))
            {
                const int row = int(input.clickUIY - StorageUILayout::GridTop) / StorageUILayout::Cell;
                bool moved = false;
                if (input.clickUIY >= StorageUILayout::GridTop && row >= 0 && row < 4 &&
                    input.clickUIX >= StorageUILayout::BagLeft &&
                    input.clickUIX < StorageUILayout::BagLeft + StorageUILayout::Cell * 6)
                {
                    const int column = int(input.clickUIX - StorageUILayout::BagLeft) / StorageUILayout::Cell;
                    moved = inventory.TransferSlotTo(row * 6 + column,
                                                     facility->storage,
                                                     HomeFacility::StorageCapacity);
                }
                else if (input.clickUIY >= StorageUILayout::GridTop && row >= 0 && row < 2 &&
                         input.clickUIX >= StorageUILayout::ChestLeft &&
                         input.clickUIX < StorageUILayout::ChestLeft + StorageUILayout::Cell * 6)
                {
                    const int column =
                        int(input.clickUIX - StorageUILayout::ChestLeft) / StorageUILayout::Cell;
                    moved = facility->storage.TransferSlotTo(row * 6 + column, inventory);
                }
                Notify(moved ? "아이템을 옮겼습니다." : "빈 칸·착용 중 장비·목적지 공간을 확인하세요.");
                input.moveClicked = false;
            }
            return;
        }
    }
    if (!humanInteractionTarget.empty())
    {
        const auto* npc = infiniteWorld.FindHuman(humanInteractionTarget);
        if (!npc || npc->health <= 0 || Distance(world.player, npc->position) >= 3 || input.pressed['c'] ||
            input.pressed['\t'])
            humanInteractionTarget.clear();
        else
        {
            if (input.pressed[27] || input.pressed['r'] || input.pressed['2'])
                humanInteractionTarget.clear();
            else if (input.pressed['1'])
            {
                const int previousAmity = npc->amity;
                Notify(infiniteWorld.InteractHuman(humanInteractionTarget,
                                                   world.player,
                                                   inventory,
                                                   world.scene));
                const auto* updated = infiniteWorld.FindHuman(humanInteractionTarget);
                if (intro.stage == 6 && updated && updated->amity > previousAmity)
                {
                    intro.humanContact = true;
                }
            }
            input.pressed[27] = input.pressed['r'] = input.pressed['1'] = input.pressed['2'] = false;
            input.moveClicked = false;
            return;
        }
    }
    if (input.pressed['j'])
    {
        notebookOpen = !notebookOpen && inventory.Count(ResourceItem::FieldNotebook) > 0;
        input.pressed['j'] = false;
    }
    if (input.pressed[27] && notebookOpen)
    {
        notebookOpen = false;
        input.pressed[27] = false;
    }
    if (input.pressed[27] && (craftingOpen || world.journal))
    {
        craftingOpen = false;
        world.journal = false;
        input.pressed[27] = false;
        input.moveClicked = false;
    }
    if (notebookOpen && input.moveClicked &&
        InventoryUILayout::Contains(input.clickUIX, input.clickUIY, 165, 225, 410, 345))
    {
        input.moveClicked = false;
    }
    if (input.pressed['\t'])
    {
        pendingPlacement = ResourceItem::Count;
        world.journal = !world.journal;
        craftingOpen = false;
        world.giraffe.Cancel();
        world.neckAction.Reset();
        input.moveClicked = false;
    }
    if (input.pressed['c'])
    {
        pendingPlacement = ResourceItem::Count;
        craftingOpen = false;
        selectedRecipe = -1;
        world.journal = false;
        world.giraffe.Cancel();
        world.neckAction.Reset();
        input.moveClicked = false;
    }
    int craftRequest = -1;
    int equipmentRequest = -1;
    int ordinaryRequest = -1;
    inventoryPage = 0;

    if (input.moveClicked && input.pointerValid)
    {
        if (!world.journal && InventoryUILayout::Contains(input.clickUIX,
                                                          input.clickUIY,
                                                          InventoryUILayout::CatalogButtonLeft,
                                                          InventoryUILayout::CraftPageTop,
                                                          InventoryUILayout::CatalogButtonWidth,
                                                          InventoryUILayout::CraftPageHeight))
        {
            craftingCatalog = true;
            craftingOpen = true;
            selectedRecipe = -1;
            input.moveClicked = false;
        }
        else if (craftingOpen && craftingCatalog &&
                 InventoryUILayout::Contains(input.clickUIX,
                                             input.clickUIY,
                                             InventoryUILayout::CatalogLeft,
                                             InventoryUILayout::CatalogTop,
                                             InventoryUILayout::CatalogWidth,
                                             InventoryUILayout::CatalogHeight))
        {
            if (InventoryUILayout::Contains(input.clickUIX,
                                            input.clickUIY,
                                            InventoryUILayout::CategoryLeft,
                                            InventoryUILayout::CategoryTop,
                                            InventoryUILayout::CategoryWidth * 4,
                                            InventoryUILayout::CategoryHeight))
            {
                craftingCategory =
                    int(input.clickUIX - InventoryUILayout::CategoryLeft) / InventoryUILayout::CategoryWidth;
                selectedRecipe = -1;
            }
            else if (InventoryUILayout::Contains(input.clickUIX,
                                                 input.clickUIY,
                                                 InventoryUILayout::CatalogGridLeft,
                                                 InventoryUILayout::CatalogGridTop,
                                                 InventoryUILayout::CatalogCell * 6,
                                                 InventoryUILayout::CatalogCell * 2))
            {
                const int cell = int(input.clickUIX - InventoryUILayout::CatalogGridLeft) /
                                     InventoryUILayout::CatalogCell +
                                 6 * (int(input.clickUIY - InventoryUILayout::CatalogGridTop) /
                                      InventoryUILayout::CatalogCell);
                int visible = 0;
                for (int i = 0; i < int(CraftingSystem::Recipes().size()); ++i)
                {
                    if (CraftingSystem::Category(CraftingSystem::Recipes()[i].output) == craftingCategory)
                    {
                        if (visible == cell)
                        {
                            selectedRecipe = i;
                        }
                        ++visible;
                    }
                }
            }
            else if (selectedRecipe >= 0 && InventoryUILayout::Contains(input.clickUIX,
                                                                        input.clickUIY,
                                                                        InventoryUILayout::CatalogMakeLeft,
                                                                        InventoryUILayout::CatalogMakeTop,
                                                                        InventoryUILayout::CatalogMakeWidth,
                                                                        InventoryUILayout::CatalogMakeHeight))
            {
                craftRequest = selectedRecipe;
            }
            input.moveClicked = false;
        }
        else if (craftingOpen && !craftingCatalog && selectedRecipe >= 0 &&
                 InventoryUILayout::Contains(input.clickUIX,
                                             input.clickUIY,
                                             InventoryUILayout::DetailLeft,
                                             InventoryUILayout::DetailTop,
                                             InventoryUILayout::DetailWidth,
                                             InventoryUILayout::DetailHeight))
        {
            if (InventoryUILayout::Contains(input.clickUIX,
                                            input.clickUIY,
                                            InventoryUILayout::MakeLeft,
                                            InventoryUILayout::MakeTop,
                                            InventoryUILayout::MakeWidth,
                                            InventoryUILayout::MakeHeight))
            {
                craftRequest = selectedRecipe;
            }
            input.moveClicked = false;
        }
        else if (world.journal || InventoryBarLayout::BarBounds().Contains(input.clickUIX, input.clickUIY))
        {
            int index = InventoryBarLayout::Hit(input.clickUIX, input.clickUIY);
            if (index < 0 && world.journal)
                index = InventoryBarLayout::Hit(input.clickUIX,
                                                input.clickUIY,
                                                true,
                                                inventory.OrdinaryCapacity() > 7);
            if (index >= 0 && index < Inventory::PlayerSlots)
                ordinaryRequest = index;
            else if (index >= 11)
                ordinaryRequest = InventoryBarLayout::ItemIndex(index);
            else if (index >= Inventory::PlayerSlots)
                equipmentRequest = index - Inventory::PlayerSlots;
            input.moveClicked = false;
            world.giraffe.Cancel();
        }
    }

    if (craftRequest >= 0)
    {
        const auto availability = RecipeAvailability(craftRequest, world.player);
        if (!availability.Ready())
        {
            std::string reason = CraftingSystem::StatusText(availability);
            for (int i = 0; i < availability.missingCount; ++i)
            {
                reason += std::string(i == 0 ? " · " : ", ") +
                          HarvestableObject::Name(availability.missing[i].item) + " " +
                          std::to_string(availability.missing[i].count) + "개 부족";
            }
            Notify(reason);
        }
        else
        {
            const bool crafted = CraftingSystem::Craft(inventory,
                                                       craftRequest,
                                                       NearCookingHeat(world.player),
                                                       NearInstalledPot(world.player));
            if (crafted)
            {
                itemMadeSoundPending = true;
                const ResourceItem craftedItem = CraftingSystem::Recipes()[craftRequest].output;
                intro.Crafted(craftedItem);
                if (baseTutorial.stage == BaseTutorialStage::Tools && InBaseCamp(world.player))
                {
                    baseTutorial.axe = baseTutorial.axe || craftedItem == ResourceItem::Axe;
                    baseTutorial.pickaxe = baseTutorial.pickaxe || craftedItem == ResourceItem::Pickaxe;
                }
                happyVisual = .9f;
            }
            Notify(crafted ? std::string(
                                 HarvestableObject::Name(CraftingSystem::Recipes()[craftRequest].output)) +
                                 " 제작 완료"
                           : "제작 상태가 변경되었습니다. 재료와 가방을 다시 확인해주세요.");
        }
    }

    for (int slot = 0; slot < (inventory.OrdinaryCapacity() > 7 ? 17 : 11); ++slot)
    {
        const bool equipment = InventoryBarLayout::IsEquipment(slot);
        const int ordinary = InventoryBarLayout::ItemIndex(slot);
        if (equipment ? equipmentRequest != slot - Inventory::PlayerSlots
                      : !(ordinaryRequest == ordinary || (slot < 7 && input.pressed['1' + slot])))
            continue;
        const bool chosen = equipment ? inventory.SelectEquipment(slot - Inventory::PlayerSlots)
                                      : inventory.Select(0, ordinary);
        if (!chosen)
        {
            if (equipment)
                Notify(
                    "가방에서 해당 장비를 선택해 착용하세요. 해제하려면 기본 7칸의 여유가 필요하며 가방 추가 칸을 먼저 비워야 합니다.");
            else
            {
                inventory.Deselect();
                pendingPlacement = ResourceItem::Count;
                Notify("빈손 상태 · 모닥불 앞에서 R로 냄비 회수 / C로 제작");
            }
            continue;
        }
        if (equipment && inventory.Selected() == ResourceItem::Count)
        {
            Notify("장비를 해제해 일반 가방으로 옮겼습니다.");
            continue;
        }
        ResourceItem item = inventory.Selected();
        if (item == ResourceItem::FieldNotebook)
        {
            notebookOpen = true;
            world.journal = false;
            continue;
        }
        if (item == ResourceItem::Torch || item == ResourceItem::ResinTorch)
        {
            world.neckAction.Reset();
            Notify("꼬리로 횃불 들기 · 장착 중 연료 소모 / 횃불 칸을 다시 눌러 해제하세요.");
            continue;
        }
        pendingPlacement = ResourceItem::Count;
        if (IsFacilityKit(item))
        {
            pendingPlacement = item;
            placementQuarterTurns = 0;
            craftingOpen = world.journal = false;
            world.giraffe.Cancel();
            world.neckAction.Reset();
            Notify(IsRotatableDecor(item) ? "설치 미리보기 · R 회전 / 왼쪽 클릭 / ESC 취소"
                                          : "설치 미리보기 · 빈 땅 클릭 / ESC 취소");
            continue;
        }
        if (item == ResourceItem::ClimateHerb && inventory.UseClimateHerb())
        {
            Notify("기후 약초 사용: 60초 동안 폭염·혹한 보호 (체온은 서서히 회복)");
            continue;
        }
        const float freshness = inventory.Freshness(inventory.SelectedIndex());
        if (ItemNutrition(item).fullness > 0)
        {
            Notify(std::string(HarvestableObject::Name(item)) +
                   " 선택 · R 섭취 / Shift+R 굽기·건조·상호작용");
            continue;
        }
        const auto nutrition = ItemNutrition(item, freshness);
        if ((nutrition.health > 0 && stats.health < stats.MaxHealth()) ||
            (nutrition.fullness > 0 && stats.survival.Fullness() < 100))
        {
            inventory.RemoveSelected();
            const int recovery =
                nutrition.health + (nutrition.fullness > 0 && stats.HasAnimalTrait(0) ? 4 : 0);
            stats.health = std::min(stats.MaxHealth(), stats.health + recovery);
            stats.survival.Feed(nutrition.fullness);
            Notify(std::string(HarvestableObject::Name(item)) +
                   (Inventory::ShelfLifeDays(item) > 0 && freshness <= .25f
                        ? (freshness <= 0 ? " 사용 / 오래된 음식 · 기본 회복 효과 50%"
                                          : " 사용 / 오래된 음식 · 기본 회복 효과 75%")
                        : " 사용 / 체력·포만감 회복"));
        }
        else
            Notify(std::string(HarvestableObject::Name(item)) + " 선택 / 생존용품은 재선택하면 해제");
    }
    if (world.journal)
        input.moveClicked = false;
    if (pendingPlacement != ResourceItem::Count)
    {
        if (inventory.Selected() != pendingPlacement || (!intro.survivalMode && intro.Active()))
        {
            pendingPlacement = ResourceItem::Count;
        }
        else if (input.pointerValid)
        {
            if (input.pressed['r'] && IsRotatableDecor(pendingPlacement))
            {
                placementQuarterTurns = (placementQuarterTurns + 1) % 4;
                input.pressed['r'] = false;
            }
            placementPreviewVisible = !craftingOpen && !notebookOpen &&
                                      !InventoryBarLayout::BarBounds().Contains(input.pointerUIX, input.pointerUIY);
            const Vec3 point = input.moveClicked ? input.moveTarget : input.cursorWorld;
            placementPosition = {point.x, 0, point.z};
            if (IsFloorDecor(pendingPlacement) || IsFenceDecor(pendingPlacement))
            {
                const Vec3 center = BaseCampCenter();
                constexpr float step = HomeBase::DecorGridStep;
                placementPosition.x = center.x + step * std::round((placementPosition.x - center.x) / step);
                placementPosition.z = center.z + step * std::round((placementPosition.z - center.z) / step);
            }
            placementFailure = CheckFacilityPlacement(placementPosition, world.player, false,
                                                       pendingPlacement, placementQuarterTurns);
            placementValid = placementFailure == PlacementFailure::None;
            if (input.moveClicked)
            {
                if (!craftingOpen && !notebookOpen)
                {
                    PlaceFacility(world, placementPosition);
                }
                input.moveClicked = false;
            }
        }
        else if (IsRotatableDecor(pendingPlacement))
        {
            input.pressed['r'] = false;
        }
    }
}

void FirstLevel::Update(World& world, Input& input, float dt)
{
    conversationGestureRemaining = std::max(0.f, conversationGestureRemaining - dt);
    giftExchange.remaining = std::max(0.f, giftExchange.remaining - dt);

    // Legacy tutorial stage six now records exploration instead of human social contact.
    if (!intro.survivalMode && intro.stage == 6 && InfiniteWorldManager::OutsideVillageMap(world.player))
    {
        intro.humanContact = true;
    }

    const auto syncFreshness = [&]()
    {
        const double day = TimeWeatherManager::Instance().Settings().secondsPerDay;
        inventory.SetFreshnessContext(world.elapsed, day);
        for (auto& facility : home.facilities)
        {
            facility.storage.SetFreshnessContext(world.elapsed, day, facility.HasStorage());
        }
    };
    syncFreshness();
    for (int kind = 0; kind < 5; ++kind)
    {
        const auto item = static_cast<ResourceItem>(int(ResourceItem::PlantFiber) + kind);
        if (inventory.Count(item) > 0)
        {
            discoveryMask |= 1u << kind;
        }
        for (const auto& resource : resources)
        {
            if (resource.Item() == item && !resource.Depleted() &&
                Distance(world.player, resource.position) < 6)
            {
                discoveryMask |= 1u << kind;
            }
        }
        for (const auto& chunk : infiniteWorld.Chunks())
        {
            for (const auto& resource : chunk.second.resources)
            {
                if (resource.harvest.Item() == item && !resource.harvest.Depleted() &&
                    Distance(world.player, resource.harvest.position) < 6)
                {
                    discoveryMask |= 1u << kind;
                }
            }
        }
    }
    if (inventory.Count(ResourceItem::FieldNotebook) == 0)
    {
        notebookOpen = false;
    }
    world.moving = world.running = false;
    if (input.pressed[27])
    {
        if (dialogueResident >= 0 || !dialogueVisitor.empty())
        {
            dialogueResident = -1;
            dialogueVisitor.clear();
            input.Consume();
            return;
        }
        world.paused = !world.paused;
        input.Consume();
        return;
    }

    if (world.paused)
    {
        if (input.pressed['n'])
        {
            const bool unrecovered = std::any_of(loot.begin(),
                                                 loot.end(),
                                                 [](const LootBag& bag)
                                                 {
                                                     return bag.deathDrop && !bag.Empty();
                                                 });
            const bool hasVisitors = std::any_of(animals.begin(), animals.end(),
                                                [](const AnimalNPC& animal) { return animal.visitingBase; });
            if (!home.facilities.empty() || unrecovered || hasVisitors || baseExpansion > 0)
            {
                Notify(
                    "설치된 시설, 초대한 주민 또는 미회수 가방이 있습니다. 저장한 뒤 L로 시작 화면에 돌아갈 수 있습니다.");
                input.Consume();
                return;
            }
            const float carriedElapsed = world.elapsed;
            const bool restoreBase = baseCampEnabled;
            baseCampEnabled = false;
            Generate(seed + 1u);
            craftingOpen = false;
            inventoryPage = 0;
            Enter(world);
            if (restoreBase)
            {
                EnableBaseCamp();
                world.player = world.camera = BaseCampCenter();
            }
            world.revealRequested = true;
            world.elapsed = carriedElapsed;
            inventory.SetFreshnessContext(world.elapsed,
                                          TimeWeatherManager::Instance().Settings().secondsPerDay);
            input.Clear();
        }
        input.Consume();
        return;
    }

    // Visual idle clock also advances while tutorial guidance holds gameplay time.
    // The pause branch above and application focus guard still stop it.
    world.idleTime += dt;
    surpriseVisual = std::max(0.f, surpriseVisual - dt);
    happyVisual = std::max(0.f, happyVisual - dt);
    BeginDeath(world);
#ifndef NDEBUG
    if (deathTimer <= 0 && input.pressed['k'] && (baseTutorial.Active() || intro.Active()))
    {
        if (baseTutorial.Active())
        {
            baseTutorial.stage = BaseTutorialStage::Complete;
        }
        else if (!intro.survivalMode)
        {
            StartWelcome(world);
        }
        intro.stage = intro.StageCount();
        intro.speaking = false;
        craftingOpen = craftingCatalog = false;
        world.journal = false;
        humanInteractionTarget.clear();
        pendingPlacement = ResourceItem::Count;
        world.giraffe.Cancel();
        world.neckAction.Reset();
        Notify("[개발자] 튜토리얼을 건너뛰었습니다.");
        Profiler::Add(PerfCounter::TutorialTransitions);
        input.Consume();
        return;
    }
#endif
    if (deathTimer <= 0 && intro.Active() &&
        (intro.speaking || (input.pressed['h'] && !InBaseCamp(world.player))))
    {
        CpuScope tutorialScope(CpuMetric::StartingTutorial);
        intro.speaking = true;
        world.neckAction.Reset();
        MovePlayer(world, input, dt);
        world.camera = world.camera + (world.player - world.camera) * (1 - std::exp(-5.f * dt));
        if (input.pressed['r'] || input.pressed[' '] || input.pressed[13])
        {
            const int previousStage = intro.stage;
            intro.Acknowledge();
            if (!intro.Active() && !intro.survivalMode)
            {
                StartWelcome(world);
            }
            if (intro.stage != previousStage)
            {
                Profiler::Add(PerfCounter::TutorialTransitions);
            }
        }
        input.Consume();
        return;
    }
    if (deathTimer <= 0 && intro.Active() && intro.Ready(Distance(world.player, {}) < 20))
    {
        CpuScope tutorialScope(CpuMetric::StartingTutorial);
        intro.Next();
        Profiler::Add(PerfCounter::TutorialTransitions);
        craftingOpen = false;
        world.journal = false;
        humanInteractionTarget.clear();
        world.giraffe.Cancel();
        world.neckAction.Reset();
        input.Consume();
        return;
    }
    if (baseTutorial.stage == BaseTutorialStage::Meal && baseTutorial.ate && deathTimer <= 0 &&
        inventory.Add(ResourceItem::Torch, 1))
    {
        baseTutorial.stage = BaseTutorialStage::NightExploration;
        questCompleteSoundPending = true;
        Profiler::Add(PerfCounter::TutorialTransitions);
        Notify("횃불을 받았습니다. 밤이 되었으니 횃불을 준비하고 바닥 문으로 나가세요.");
    }
    infiniteWorld.SetTutorialGuidance(!intro.survivalMode && intro.Active());
    world.time += dt;
    world.elapsed += dt;
    for (auto& resource : resources)
    {
        resource.RefreshFruit(world.elapsed);
        resource.RefreshNocturnal();
    }
    infiniteWorld.RefreshFruit(world.elapsed);
    {
        CpuScope fuel(CpuMetric::HomeBase);
        for (auto& facility : home.facilities)
        {
            const bool tutorialFire = baseTutorial.stage == BaseTutorialStage::Meal && !baseTutorial.roasted &&
                                      facility.kind == FacilityKind::Campfire && InBaseCamp(facility.position);
            if (!tutorialFire)
            {
                facility.Burn(dt);
            }
        }
        if (stats.health > 0 && deathTimer <= 0)
        {
            inventory.UpdateTorch(dt);
        }
    }
    syncFreshness();
    attackVisual = std::max(0.f, attackVisual - dt);
    hurtVisual = std::max(0.f, hurtVisual - dt);
    pickupVisual = world.moving || world.neckAction.Busy() || deathTimer > 0 || hurtVisual > 0
                       ? 0.f : std::max(0.f, pickupVisual - dt);
    consumeVisual = world.neckAction.Busy() || deathTimer > 0 || hurtVisual > 0
                        ? 0.f : std::max(0.f, consumeVisual - dt);
    invulnerability = std::max(0.f, invulnerability - dt);
    noticeTimer = std::max(0.f, noticeTimer - dt);
    for (auto& bag : loot)
    {
        if (!bag.deathDrop && !bag.harvestDrop)
        {
            bag.remainingTime -= dt;
        }
    }
    RemoveExpiredLoot();

    if (deathTimer > 0)
    {
        cookingConfirmation = 0;
        deathTimer -= dt;
        if (deathTimer <= 0)
        {
            world.player = world.camera = baseCampEnabled ? BaseCampCenter() : Vec3{};
            world.revealRequested = true;
            if (baseCampEnabled)
            {
                infiniteWorld.Suspend(world.scene);
            }
            stats.health = stats.MaxHealth();
            stats.ResetTemperature();
            stats.survival.Reset();
            invulnerability = 3.f;
        }
        input.Consume();
        return;
    }

    auto weather = TimeWeatherManager::Instance().State();
    if (intro.Active())
    {
        weather.season = Season::Spring;
        weather.temperatureCelsius = 18;
        if (intro.stage == 4 && (stats.Temperature() > 20 || inventory.Equipped(ResourceItem::WinterCoat)))
        {
            weather.season = Season::Winter;
            weather.weather = SeasonalWeather::SevereCold;
            weather.temperatureCelsius = -8;
            if (inventory.Equipped(ResourceItem::WinterCoat))
            {
                intro.protectedSeconds += dt;
            }
        }
    }
    const bool nearCampfire = [&]()
    {
        CpuScope homeScope(CpuMetric::HomeBase);
        for (const auto& facility : home.facilities)
        {
            const float fireDistance = Distance(world.player, facility.position);
            if (facility.kind != FacilityKind::Campfire || facility.fuelSeconds <= 0 || fireDistance > 3.2f ||
                !world.ActorActive(facility.ActorName(seed)))
            {
                continue;
            }
            const Vec3 approach = facility.position +
                                  (world.player - facility.position) * (1.6f / std::max(.01f, fireDistance));
            if (ClearSegment(world.player, approach))
            {
                return true;
            }
        }
        return false;
    }();
    int thermalDamage =
        stats.UpdateTemperature(dt,
                                weather,
                                inventory.ProtectsFromHeat(weather.temperatureCelsius, !weather.isNight),
                                inventory.ProtectsFromCold(weather.temperatureCelsius),
                                nearCampfire,
                                inventory.ProtectsFromRain() || inventory.ClimateProtectionRemaining() > 0,
                                inventory.Equipped(ResourceItem::OwlCloak));
    if (thermalDamage > 0)
    {
        RecordSurvivalHealthChange(-thermalDamage, stats.Temperature() < 37. ? "추위" : "더위");
    }

    inventory.UpdateProtection(dt, weather.temperatureCelsius, !weather.isNight, weather.raining);
    if (stats.health > 0 && !seat.facility && !world.journal && humanInteractionTarget.empty())
    {
        MovePlayer(world, input, dt);
        if (world.moving)
        {
            pickupVisual = 0;
            giftExchange.remaining = 0.f;
        }
    }
    int hungerDamage = 0;
    if (!intro.Active())
    {
        CpuScope survivalScope(CpuMetric::Survival);
        const bool thermalDanger = stats.TemperatureDangerous() || thermalDamage > 0;
        hungerDamage = stats.survival.Update(dt, stats.health, world.running, stats.MaxHealth(), thermalDanger);
        stats.health -= hungerDamage;
        if (hungerDamage != 0)
        {
            RecordSurvivalHealthChange(-hungerDamage, hungerDamage > 0 ? "허기" : "포만감 회복");
        }
        Profiler::Add(PerfCounter::HungerDamage, std::max(0, hungerDamage));
        Profiler::Set(PerfCounter::Fullness, static_cast<std::uint64_t>(stats.survival.Fullness() * 1000));
    }
    if (thermalDamage > 0 || hungerDamage > 0)
    {
        hurtVisual = .25f;
        surpriseVisual = .8f;
    }
    if (stats.health <= 0)
    {
        BeginDeath(world);
        input.Consume();
        return;
    }
    UpdateResidents(world, dt);
    UpdateBoss(world, dt);
    if (stats.health <= 0)
    {
        BeginDeath(world);
        input.Consume();
        return;
    }
    int humanDamage = infiniteWorld.UpdateHumans(dt,
                                                 world.player,
                                                 stats.health > 0 && !intro.Active(),
                                                 world.scene,
                                                 stats.HasAnimalTrait(2) ? 9.6f : 12.f,
                                                 [this](MonsterSpecies species, Vec3 position)
                                                 {
                                                     DropMonsterReward(species, position);
                                                     Notify("독 피해로 몬스터 처치 · R로 전리품 줍기");
                                                 },
                                                 [this, &world](MonsterSpecies species, bool rolling, Vec3 position)
                                                 {
                                                     const auto sound = species == MonsterSpecies::Bee
                                                                            ? MonsterSound::Bee
                                                                        : species == MonsterSpecies::Scorpion
                                                                            ? MonsterSound::Scorpion
                                                                        : rolling ? MonsterSound::PillbugRoll
                                                                                  : MonsterSound::PillbugImpact;
                                                     auto& cue = monsterSounds[static_cast<size_t>(sound)];
                                                     if (!cue.pending || Distance(position, world.player) <
                                                                             Distance(cue.position, world.player))
                                                     {
                                                         cue = {true, position};
                                                     }
                                                 }, dialogueVisitor);
    if (humanDamage > 0 && invulnerability <= 0)
    {
        stats.health = std::max(0, stats.health - std::max(1, humanDamage - Defense()));
        playerHitSoundPending = true;
        invulnerability = .55f;
        hurtVisual = .25f;
        surpriseVisual = .8f;
        if (stats.health == 0)
        {
            BeginDeath(world);
            input.Consume();
            return;
        }
    }
    if (world.journal || !humanInteractionTarget.empty())
    {
        if (world.journal && humanInteractionTarget.empty() && !cookingConfirmation && input.pressed['r'] &&
            !input.sprintHeld)
        {
            EatSelectedFood();
        }
        UpdateEnemies(world, dt);
        input.Consume();
        return;
    }
#ifndef NDEBUG
    // Debug-only, edge-triggered shortcut. Supply materials separately from quest turn-in rewards.
    if (input.pressed['k'])
    {
        CpuScope scope(CpuMetric::Interaction);
        std::string materialsNotice = "기본 재료 10종 각 37개 지급";
        if (!inventory.GiveDeveloperMaterials())
        {
            Inventory supplies;
            supplies.SetFreshnessContext(world.elapsed,
                                         TimeWeatherManager::Instance().Settings().secondsPerDay);
            if (loot.size() < 256 && supplies.GiveDeveloperMaterials() &&
                StoreOverflow(supplies, world.player))
                materialsNotice = "개발 재료 10종 각 37개는 발밑 보급 가방에서 회수하세요";
            else
                materialsNotice = "보급 가방 생성 불가: 바닥 가방을 먼저 회수하세요";
        }

        if (welcomeActive && !welcomeComplete)
        {
            welcomeResin = welcomeStone = welcomeRepaired = welcomeComplete = true;
            world.friendships = std::max(world.friendships, 2);
            world.finishedTime = world.elapsed;
            SyncWelcome(world);
            Notify("[개발자] 마을의 첫 불빛 완료 · " + materialsNotice);
            input.Consume();
            return;
        }
        if (guardActive)
        {
            for (auto& enemy : enemies)
            {
                enemy.health = 0;
            }
            Interact(world, true);
        }
        else if (errandActive)
        {
            herbsCollected.fill(true);
            Interact(world, true);
        }
        else
        {
            Notify("[개발자] 수락한 퀘스트가 없습니다. R 또는 F로 먼저 수락하세요.");
        }
        Notify(notice + " · " + materialsNotice);
        input.Consume();
        return;
    }
#endif
    if (input.pressed['h'] && dialogueResident < 0 && dialogueVisitor.empty() && !openStorage &&
        TravelThroughHatch(world, true))
    {
        input.Consume();
        return;
    }

    if (input.pressed['f'])
        AcceptGuardMission(world);

    if (input.pressed['r'] && !seat.facility)
    {
        if (!AdvanceResidentDialogue(world) && !TravelThroughHatch(world) &&
            !InteractFacility(world, true) &&
            (cookingConfirmation || input.sprintHeld || !EatSelectedFood()) && !RecoverLoot(world))
        {
            Interact(world);
        }
    }

    if (input.sprintHeld && input.pressed['q'] && stats.potions > 0 && stats.health < stats.MaxHealth())
    {
        --stats.potions;
        stats.health = std::min(stats.MaxHealth(), stats.health + 45);
        Notify("회복약 사용: 체력 +45");
    }

    UpdateEnemies(world, dt);
    world.camera = world.camera + (world.player - world.camera) * (1 - std::exp(-5.f * dt));
    input.Consume();
}
} // namespace tutorial
