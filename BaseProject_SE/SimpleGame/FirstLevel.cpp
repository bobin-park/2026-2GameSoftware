#include "stdafx.h"
#include "FirstLevel.h"
#include "Profiler.h"
#include "TimeWeatherManager.h"
#include "TreeHarvestRewards.h"
#include <algorithm>
#include <limits>
#include <queue>
#include <random>

namespace tutorial
{
constexpr float FirstLevel::CellSize;
constexpr float FirstLevel::HalfSize;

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

Vec3 FirstLevel::ObstaclePosition(int index) const
{
    return CellCenter(index) +
           InfiniteWorldManager::ResourceOffset(seed, index % Side, index / Side, ResourceScatter());
}

bool FirstLevel::Connected() const
{
    return WorldManager::Connected(cells);
}

bool FirstLevel::CanWalk(Vec3 p) const
{
    if (!std::isfinite(p.x) || !std::isfinite(p.z))
        return false;
    for (const auto& facility : home.facilities)
    {
        if (Distance(p, facility.position) < 1.5f)
        {
            const Actor* actor = collisionScene ? collisionScene->Find(facility.ActorName(seed)) : nullptr;
            if (!collisionScene || !actor || collisionScene->IsActive(actor->Id()))
            {
                return false;
            }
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
    attackVisual = hurtVisual = deathTimer = 0;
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
        animal.walkPhase = 0.f;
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
    Notify(intro.Active() ? "박박사: 첫 하루를 시작하자. E로 안내를 확인해."
                          : "시작 튜토리얼 완료 — 자유롭게 생활하거나 피프의 선택 의뢰를 받아 보세요.");
}

bool FirstLevel::CanPlaceFacility(Vec3 position, Vec3 player, bool restoring) const
{
    CpuScope scope(CpuMetric::HomeBase);
    if (!std::isfinite(position.x) || !std::isfinite(position.z) || std::abs(position.x) > 1000000 ||
        std::abs(position.z) > 1000000)
    {
        return false;
    }
    const int cell = CellIndex(position);
    const bool outside = InfiniteWorldManager::OutsideVillageMap(position);
    if ((!outside && (cell < 0 || cells[cell] != 0)) || position.y != 0 ||
        home.facilities.size() >= HomeBase::MaximumFacilities)
    {
        return false;
    }
    if (!restoring && ((!intro.survivalMode && intro.Active()) || Distance(position, player) < 1.5f))
    {
        return false;
    }
    for (const auto& resource : resources)
    {
        if ((!resource.Depleted() || resource.KeepsTree()) && Distance(position, resource.position) < 2.f)
        {
            return false;
        }
    }
    for (size_t i = 0; errandActive && i < herbSites.size(); ++i)
    {
        if (!herbsCollected[i] && Distance(position, herbSites[i]) < 2.f)
        {
            return false;
        }
    }
    if (welcomeActive && ((!welcomeResin && Distance(position, welcomeResinPosition) < 2.f) ||
                          (!welcomeStone && Distance(position, welcomeStonePosition) < 2.f)))
    {
        return false;
    }
    for (const auto& facility : home.facilities)
    {
        if (Distance(position, facility.position) < 2.2f)
        {
            return false;
        }
    }
    // Check the footprint against blocked ground tiles, including along the map edge.
    for (float z : {-1.1f, 0.f, 1.1f})
    {
        for (float x : {-1.1f, 0.f, 1.1f})
        {
            const int occupied = CellIndex(position + Vec3{x, 0, z});
            if (occupied >= 0 && cells[occupied] != 0)
            {
                return false;
            }
        }
    }
    return infiniteWorld.CanPlaceFacility(position, restoring);
}

bool FirstLevel::PlaceFacility(World& world, Vec3 position)
{
    const ResourceItem kit = pendingPlacement;
    if (kit == ResourceItem::GardenKit && std::count_if(home.facilities.begin(),
                                                        home.facilities.end(),
                                                        [](const HomeFacility& facility)
                                                        {
                                                            return facility.kind == FacilityKind::Garden;
                                                        }) >= 2)
    {
        Notify("텃밭은 최대 2개까지 설치할 수 있습니다. 꾸러미는 소비하지 않습니다.");
        return false;
    }
    if (!IsFacilityKit(kit) || inventory.Selected() != kit || !CanPlaceFacility(position, world.player))
    {
        Notify("설치 불가 · 호수나 채집물, 기존 시설과 겹치지 않는 빈 땅을 선택하세요.");
        return false;
    }
    Inventory next = inventory;
    if (!next.RemoveSelected())
    {
        return false;
    }
    HomeFacility facility;
    facility.id = home.nextId;
    facility.kind = kit == ResourceItem::StorageKit      ? FacilityKind::Storage
                    : kit == ResourceItem::CampfireKit   ? FacilityKind::Campfire
                    : kit == ResourceItem::DryingRackKit ? FacilityKind::DryingRack
                    : kit == ResourceItem::GardenKit     ? FacilityKind::Garden
                                                         : FacilityKind::Cooking;
    facility.position = position;
    facility.fuelSeconds = facility.kind == FacilityKind::Campfire ? 60 : 0;
    facility.storage.SetFreshnessContext(world.elapsed,
                                         TimeWeatherManager::Instance().Settings().secondsPerDay,
                                         facility.kind == FacilityKind::Storage);
    home.facilities.push_back(facility);
    inventory = next;
    ++home.nextId;
    pendingPlacement = ResourceItem::Count;
    world.giraffe.Cancel();
    world.neckAction.Reset();
    Notify("설치 완료 · 가까이 다가가 E로 사용하세요.");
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
    if (stats.health >= stats.MaxHealth() && stats.survival.Fullness() >= 100)
    {
        Notify("체력과 포만감이 가득 차 있습니다. 음식은 소모하지 않습니다.");
        return true;
    }
    if (!inventory.RemoveSelected())
    {
        return true;
    }
    const int recovery = nutrition.health + (stats.HasAnimalTrait(0) ? 4 : 0);
    stats.health = std::min(stats.MaxHealth(), stats.health + recovery);
    stats.survival.Feed(nutrition.fullness);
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

bool FirstLevel::InteractFacility(World& world)
{
    if (intro.Active())
    {
        return false;
    }
    HomeFacility* nearest = nullptr;
    float nearestDistance = 3.2f;
    for (auto& facility : home.facilities)
    {
        const float distance = Distance(world.player, facility.position);
        const Vec3 approach =
            facility.position + (world.player - facility.position) * (1.6f / std::max(.01f, distance));
        if (distance > nearestDistance || !world.ActorActive(facility.ActorName(seed)) ||
            !ClearSegment(world.player, approach))
        {
            continue;
        }
        nearest = &facility;
        nearestDistance = distance;
    }
    if (nearest)
    {
        auto& facility = *nearest;
        craftingOpen = false;
        world.journal = false;
        pendingPlacement = ResourceItem::Count;
        if (facility.kind == FacilityKind::Campfire)
        {
            openStorage = 0;
            if (inventory.Selected() == ResourceItem::ClayPot)
            {
                Notify(facility.PlacePot(inventory)
                           ? "냄비를 모닥불에 올렸습니다. 불을 켜고 제작창에서 수프를 조리하세요."
                           : "이미 냄비가 올라가 있습니다. 빈손 상태에서 E로 회수하세요.");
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
                const bool roasted = facility.Roast(inventory);
                if (roasted)
                {
                    happyVisual = .9f;
                }
                Notify(
                    roasted
                        ? "굽기 완료 · 재료 1개 / 연료 2초 사용 · 가방에서 선택해 먹으세요."
                        : "굽기 실패 · 연료 2초와 가방 공간이 필요합니다. 목재를 선택하고 E로 보충하세요.");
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
                                 : "건조 시작 · 반나절 뒤 E로 회수하세요.");
            }
            else
            {
                Notify(wasDrying
                           ? "건조 중 또는 가방 공간 부족 · 남은 시간 " +
                                 std::to_string(int(std::max(0., facility.readyAt - world.elapsed))) + "초"
                           : "신선한 바나나·버섯·미역을 선택하고 E로 건조하세요.");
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
                Notify("빈 텃밭 · G를 누른 채 숫자키로 바나나/코코넛 선택 → G를 놓고 E로 1개 심기");
            }
        }
        else if (facility.kind == FacilityKind::Storage)
        {
            openStorage = openStorage == facility.id ? 0 : facility.id;
            Notify("보관함 · 아이템 클릭으로 묶음 이동 / 보관 중 음식 신선도 감소 속도 1/2");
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
            Notify("소담: 따뜻한 한 끼 1개를 부탁할게. E 다시 눌러 수락 / ESC 취소");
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
        Notify("소담에게 따뜻한 한 끼 1개 전달? E로 확정 / ESC 취소 · 과일쌈 제작법·친밀도·금화·경험치 보상");
    }
    else if (cookingErrand.Deliver(issuer, inventory))
    {
        cookingConfirmation = 0;
        stats.gold = std::min(1000000, stats.gold + CookingErrand::GoldReward);
        stats.AddExperience(CookingErrand::ExperienceReward);
        auto& animal = animals[issuer];
        const int before = animal.affection;
        animal.affection = std::min(100, animal.affection + CookingErrand::AffectionReward);
        ReactToAffectionGain(issuer, animal.affection - before);
        if (animal.affection == 100)
        {
            stats.UnlockAnimalTrait(static_cast<unsigned>(animal.species));
        }
        Notify("소담의 부탁 완료! 과일쌈 제작법 습득 · 친밀도 +15(최대 100) / 금화 +8 / 경험치 +40");
    }
    notice += ConversationReward(issuer);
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
        const float top = animals[i].species == AnimalSpecies::Bear ? 3.7f : 3.3f;
        if (std::abs(offset.x - offset.z) < 1.2f && height >= -.2f && height <= top &&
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
    int gain = 0;
    bool disliked = false;
    if (!animal.Give(inventory, slot, stats, TimeWeatherManager::Instance().State(), intro.Active(), gain, disliked))
    {
        Notify(animal.affection >= 100 ? "이미 최대 호감도입니다." : "지금은 이 아이템을 선물할 수 없습니다.");
        return true;
    }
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
               (intro.speaking ? " — E로 설명 확인" : " · " + intro.Progress());
    }
    if (welcomeActive && !welcomeComplete)
    {
        if (!welcomeResin || !welcomeStone)
        {
            return std::string("마을의 첫 불빛 · 수지 ") + (welcomeResin ? "완료" : "미획득") + " / 햇돌 " +
                   (welcomeStone ? "완료" : "미획득") + " [대상 클릭]";
        }
        return welcomeRepaired ? "마을의 첫 불빛 · 광장 등불 가까이에서 E로 점등"
                               : "마을의 첫 불빛 · 브루노에게 재료 전달 [E]";
    }
    if (GuardCleared())
        return "피프에게 숲길 의뢰 완료 보고하기 [E]";
    if (errandActive)
    {
        int count = int(std::count(herbsCollected.begin(), herbsCollected.end(), true));
        return count == 3 ? "약초를 모았어요! 피프에게 전달하기 [E]"
                          : "이웃을 위한 약초 모으기 [좌클릭] " + std::to_string(count) + "/3";
    }
    if (guardActive)
        return "선택 의뢰: 북서쪽 숲길의 침입자 두 명 정리";
    if (cookingErrand.stage == CookingErrandStage::Active)
    {
        return inventory.Count(ResourceItem::WarmMeal) > 0
                   ? "소담의 부탁 · 따뜻한 한 끼 1개 전달 [E]"
                   : "소담의 부탁 · 조리대에서 따뜻한 한 끼 1개 만들기";
    }
    if (intro.survivalMode)
    {
        return "자유 생존 · 식량·도구·기후 용품 준비 / 거점 설치 / 탐험";
    }
    if (!cookingErrand.Completed())
    {
        return "자유 생활 · 요리사 소담에게 음식 부탁 듣기 [E] / 피프 반복 의뢰";
    }
    return "시작 튜토리얼 완료 · 자유 생활 / 피프 E 반복 의뢰 / F 선택 숲길 의뢰";
}

void FirstLevel::UpdateResidents(World& world, float dt)
{
    CpuScope scope(CpuMetric::Residents);
    const int day = static_cast<int>(TimeWeatherManager::Instance().State().dayOfYear);
    for (auto& animal : animals)
    {
        if (animal.lastConversationDay != day)
        {
            animal.lastConversationDay = -1;
        }
    }
    for (size_t i = 0; i < residents.size(); ++i)
    {
        if (!world.ActorActive("resident/" + std::to_string(i)))
            continue;
        auto& resident = residents[i];
        auto& animal = animals[i];
        animal.walking = false;
        if (!resident.wander || dialogueResident == static_cast<int>(i) || Distance(world.player, resident.position) < 2.3f ||
            (speakingResident == static_cast<int>(i) && conversationGestureRemaining > 0))
        {
            continue;
        }
        Biome habitat{};
        const bool restricted = Terrain() == WorldTerrain::CampsiteOnly && animal.PreferredBiome(habitat);
        const auto valid = [&](Vec3 point)
        {
            const int cell = CellIndex(point);
            return cell >= 0 && (!restricted || groundBiomes[cell] == habitat) && cells[cell] == 0 &&
                   CanWalk(point);
        };
        if (!animal.hasWanderGoal)
        {
            animal.wanderWait -= dt;
            if (animal.wanderWait > 0.f)
                continue;
            std::minstd_rand random(animal.wanderSeed);
            std::uniform_real_distribution<float> angle(0.f, 6.2831853f);
            std::uniform_real_distribution<float> range(3.f, 8.f);
            for (int attempt = 0; attempt < 6; ++attempt)
            {
                const float direction = angle(random);
                const Vec3 offset = Vec3{std::sin(direction), 0, std::cos(direction)} * range(random);
                const Vec3 goal = resident.position + offset;
                if (Distance(goal, resident.home) > 22.f || !valid(goal))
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
            animal.wanderWait = .45f + static_cast<float>(animal.wanderSeed % 1200) * .001f;
        }
        if (!animal.hasWanderGoal)
            continue;
        const Vec3 delta = animal.wanderGoal - resident.position;
        const float remaining = Distance(animal.wanderGoal, resident.position);
        const float stride = std::min(remaining, dt * 1.65f);
        const Vec3 next = resident.position + delta * (stride / std::max(.0001f, remaining));
        if (valid(next) && ClearSegment(resident.position, next))
        {
            resident.position = next;
            animal.heading = std::atan2(delta.x, delta.z);
            animal.walking = stride > 0.f;
            animal.walkPhase = std::fmod(animal.walkPhase + stride * 4.8f, 6.2831853f);
            animal.hasWanderGoal = remaining > stride;
        }
        else
        {
            animal.hasWanderGoal = false;
        }
    }
}

std::string FirstLevel::ConversationReward(size_t resident, std::string* rewardLine)
{
    auto& animal = animals[resident];
    const auto& weather = TimeWeatherManager::Instance().State();
    const int gain = animal.RewardConversation(weather.dayOfYear, stats);
    ReactToAffectionGain(resident, gain);
    const char* cold = animal.IsCold(weather) ? " · 몸을 떨고 있다. 방한 의류가 필요해 보인다." : "";
    std::string reward;
    struct StageReward
    {
        ResourceItem item;
        int count;
    };
    constexpr int thresholds[] = {25, 50, 100};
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
    while (stages && animal.rewardStage < 3 && animal.affection >= thresholds[animal.rewardStage])
    {
        const auto& stage = stages[animal.rewardStage];
        if (!inventory.Add(stage.item, stage.count))
        {
            bagFull = true;
            reward += " · 선물을 주고 싶은데 공간이 없네. 자리가 생기면 다시 와!";
            break;
        }
        ++animal.rewardStage;
        receivedReward = true;
        reward += " · 보상: " + std::string(HarvestableObject::Name(stage.item)) + " ×" + std::to_string(stage.count);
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
                    : cold) + reward;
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

std::string FirstLevel::ResidentDialogueText() const
{
    if (dialogueLine == 3)
    {
        return rewardDialogue;
    }
    if (dialogueLine == 0)
    {
        return dialogueResident >= 0 ? residents[dialogueResident].line : "안녕! 이 길에서 만나다니 반가워.";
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
    const auto species = dialogueResident >= 0 ? animals[dialogueResident].species : AnimalSpecies::Bear;
    const float height = species == AnimalSpecies::Meerkat ? 3.1f : 3.85f;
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
    if (dialogueLine == 3)
    {
        dialogueResident = -1;
        rewardDialogue.clear();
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
        auto reward = ConversationReward(resident, &rewardDialogue);
        if (rewardDialogue.empty())
        {
            dialogueResident = -1;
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
        Notify(infiniteWorld.InteractHuman(dialogueVisitor, world.player, inventory, world.scene));
        dialogueVisitor.clear();
    }
    return true;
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
            Notify("브루노: 수리는 끝났어! 광장의 환영등에 다가가 E로 밝혀 줘." + ConversationReward(1));
        }
        else if (welcomeRepaired && Distance(world.player, {}) < 2.5f && ClearSegment(world.player, {}))
        {
            welcomeComplete = true;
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
            enemies.clear();
            stats.AddExperience(80);
            stats.gold = std::min(1000000, stats.gold + 12);
            Notify("피프: 숲길이 안전해졌어. 고마워! 경험치 +80 / 금화 +12");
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
            bool leveledUp = stats.AddExperience(80);
            stats.gold = std::min(1000000, stats.gold + 6);
            stats.potions = std::min(99, stats.potions + 1);
            if (errandsCompleted % 3 == 0)
                stats.charms = std::min(5, stats.charms + 1);
            Notify(leveledUp ? "피프: 고마워! 경험치 +80 / 레벨 상승! 능력치도 올랐어."
                             : "피프: 고마워! 경험치 +80 / 금화 +6 / 회복약 +1");
        }
        else
        {
            Notify("피프: 약초 세 곳을 모두 확인해 줘. 전투 없이도 충분히 성장할 수 있어.");
        }
        if (!developerCompletion)
        {
            notice += ConversationReward(0);
        }
        return;
    }

    for (size_t residentIndex = 0; residentIndex < residents.size(); ++residentIndex)
    {
        const auto& resident = residents[residentIndex];
        if (!world.ActorActive("resident/" + std::to_string(residentIndex)))
            continue;
        if (Distance(world.player, resident.position) < 2.5f && ClearSegment(world.player, resident.position))
        {
            world.residentGreetingPending = true;
            dialogueResident = static_cast<int>(residentIndex);
            dialoguePosition = resident.position;
            dialogueLine = 0;
            world.giraffe.Cancel();
            world.neckAction.Reset();
            return;
        }
    }
    Notify("주민에게 다가가 E로 대화하거나 노란 약초 표식을 찾아보세요.");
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
    if (resource.Depleted() || !resource.InNeckRange(head))
        return false;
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
    return collected ? Sound::Gather : Sound::None;
}

void FirstLevel::ResolveNeckHit(World& world, Vec3 head, NeckAction action)
{
    CpuScope scope(CpuMetric::Interaction);
    if (action == NeckAction::Gather)
    {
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
            pendingHarvestSound = HarvestSound::Gather;
            Profiler::Add(PerfCounter::NeckHits);
            Notify(resinTarget ? "호박 수지 획득! 가방 자원과 별개인 의뢰 재료입니다."
                               : "햇돌 획득! 두 재료를 모으면 브루노에게 E로 전달하세요.");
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
                Notify("몬스터 처치 · E로 전리품 줍기");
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
        int previousLevel = stats.level;
        int reward = 2;
        bool woodReward = false;
        ResourceItem struckItem = ResourceItem::Count;
        auto result = infiniteWorld.Harvest(world.neckAction.Target(),
                                            world.player,
                                            head,
                                            world.neckAction.StrikeId(),
                                            stats.Attack(),
                                            stats,
                                            inventory,
                                            world.scene,
                                            true,
                                            &struckItem);
        if (result == HarvestResult::Damaged || result == HarvestResult::Collected)
        {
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
                        }
                    }
                }
            }
            Notify((woodReward ? "목재 " + std::to_string(reward) + "개 바닥 드롭 · E 회수"
                               : "자원 +" + std::to_string(reward)) +
                   " / 경험치 +40" +
                   (stats.level > previousLevel ? " / 레벨 상승! 체력 회복" : " (Tab 가방)"));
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
        int previousLevel = stats.level;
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
            pendingHarvestSound = SoundForHarvest(resource.Item(), result);
        }
        if (result == HarvestResult::Collected)
        {
            if (resource.Item() == ResourceItem::Wood)
            {
                DropTreeMaterials(world.player, name);
            }
            else
            {
                intro.Gathered(resource.Item(), resource.RewardCount());
            }
            happyVisual = .9f;
            Notify(std::string(HarvestableObject::Name(resource.Item())) + " +" +
                   std::to_string(resource.RewardCount()) +
                   (resource.Item() == ResourceItem::Wood ? "개 바닥 드롭 · E 회수" : "개 획득") +
                   " / 경험치 +40" + (stats.level > previousLevel ? " / 레벨 상승! 체력 완전 회복" : ""));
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
            stats.AddExperience(120);
            Notify("거수의 겨울털 3개 · 경험치 120 획득. 강화 장비 제작은 후속 단계입니다.");
        }
        else
        {
            Notify("가방 공간이 부족합니다. 보상은 굴 표식에 보관되며 다시 E로 받을 수 있습니다.");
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
        Notify("겨울잠을 방해하시겠습니까? E를 다시 누르면 전투 시작 · 멀어지면 취소");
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
            stats.health = std::max(0, stats.health - std::max(1, requested - Defense()));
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
            Notify(grizzly.progress == 2 ? "거대 그리즐리 격파! 굴 표식에서 E로 보상을 회수하세요."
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
    const int gained = 25 + (enemy.level - 1) * 5;
    const bool leveledUp = stats.AddExperience(gained);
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
    Notify(leveledUp ? "레벨 상승! 최대 체력·공격력·방어력이 증가했습니다."
                     : "처치! 경험치 +" + std::to_string(gained) + " / E로 전리품 줍기");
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
    world.journal = false;
    openStorage = 0;
    pendingPlacement = ResourceItem::Count;
    cookingConfirmation = 0;
    world.giraffe.Cancel();
    world.neckAction.Reset();
    Notify("쓰러졌습니다. 물품은 사망 위치에 남습니다. 돌아가 E로 회수하세요.");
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
    for (auto& bag : loot)
    {
        const auto* actor = world.scene.Find("loot/" + std::to_string(bag.instance));
        if (!actor || !world.scene.IsActive(actor->Id()) || Distance(world.player, bag.position) > 2.5f ||
            !ClearSegment(world.player, bag.position))
        {
            continue;
        }
        nearby = true;
        if (bag.deathDrop || bag.harvestDrop)
        {
            deathDrop = deathDrop || bag.deathDrop;
            harvestDrop = harvestDrop || bag.harvestDrop;
            bag.contents.SetFreshnessContext(world.elapsed,
                                             TimeWeatherManager::Instance().Settings().secondsPerDay);
            for (int i = 0; i < Inventory::Capacity; ++i)
            {
                const int beforeWood = inventory.Count(ResourceItem::Wood);
                recovered = bag.contents.TransferSlotTo(i, inventory) || recovered;
                if (bag.harvestDrop)
                {
                    intro.Gathered(ResourceItem::Wood, inventory.Count(ResourceItem::Wood) - beforeWood);
                }
            }
            const auto retrieve = [&](int& target, int& source, int maximum)
            {
                const int moved = std::min(source, std::max(0, maximum - target));
                target += moved;
                source -= moved;
                recovered = recovered || moved > 0;
            };
            retrieve(stats.gold, bag.gold, 1000000000);
            retrieve(stats.potions, bag.potions, 1000000);
            retrieve(stats.charms, bag.charms, 1000000);
            remaining = remaining || !bag.Empty();
        }
        else
        {
            stats.gold += std::min(bag.gold, std::max(0, 1000000 - stats.gold));
            stats.potions += std::min(bag.potions, std::max(0, 99 - stats.potions));
            stats.charms += std::min(bag.charms, std::max(0, 5 - stats.charms));
            bag.remainingTime = 0;
            recovered = true;
        }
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
            stats.health = std::max(0, stats.health - std::max(1, 8 + enemy.level * 2 - Defense()));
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
                   ? "아이템 묶음을 바닥에 내려놓았습니다. 가까이에서 E로 회수하세요."
                   : "이곳에는 내려놓을 수 없습니다. 아이템은 가방에 유지됩니다.");
    }
}

void FirstLevel::HandleInventoryInput(World& world, Input& input)
{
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
            if (input.pressed[27] || input.pressed['e'] || input.pressed['2'])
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
            input.pressed[27] = input.pressed['e'] = input.pressed['1'] = input.pressed['2'] = false;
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
                intro.Crafted(CraftingSystem::Recipes()[craftRequest].output);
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
                Notify("빈손 상태 · 모닥불 앞에서 E로 냄비 회수 / C로 제작");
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
        if (item == ResourceItem::Torch)
        {
            world.neckAction.Reset();
            Notify("꼬리로 횃불 들기 · 장착 중 연료 소모 / 횃불 칸을 다시 눌러 해제하세요.");
            continue;
        }
        pendingPlacement = ResourceItem::Count;
        if (IsFacilityKit(item))
        {
            pendingPlacement = item;
            craftingOpen = world.journal = false;
            world.giraffe.Cancel();
            world.neckAction.Reset();
            Notify("설치 미리보기 · 빈 땅 클릭 / ESC 취소 · 최대 16개");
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
                   " 선택 · E 섭취 / Shift+E 굽기·건조·상호작용");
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
            placementPosition = {input.cursorWorld.x, 0, input.cursorWorld.z};
            placementValid = CanPlaceFacility(placementPosition, world.player);
            if (pendingPlacement == ResourceItem::GardenKit)
            {
                placementValid =
                    placementValid && std::count_if(home.facilities.begin(),
                                                    home.facilities.end(),
                                                    [](const HomeFacility& facility)
                                                    {
                                                        return facility.kind == FacilityKind::Garden;
                                                    }) < 2;
            }
            if (input.moveClicked)
            {
                PlaceFacility(world, placementPosition);
                input.moveClicked = false;
            }
        }
    }
}

void FirstLevel::Update(World& world, Input& input, float dt)
{
    conversationGestureRemaining = std::max(0.f, conversationGestureRemaining - dt);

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
            facility.storage.SetFreshnessContext(world.elapsed, day, facility.kind == FacilityKind::Storage);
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
        if (input.pressed['t'] && !intro.Active())
        {
            StartWelcome(world);
        }
        if (input.pressed['r'] || input.pressed['n'])
        {
            bool restart = input.pressed['r'];
            const bool unrecovered = std::any_of(loot.begin(),
                                                 loot.end(),
                                                 [](const LootBag& bag)
                                                 {
                                                     return bag.deathDrop && !bag.Empty();
                                                 });
            if (!restart && (!home.facilities.empty() || unrecovered))
            {
                Notify(
                    "설치된 거점 또는 미회수 사망 가방이 있습니다. 저장 후 이어하거나 R로 새로 시작하세요.");
                input.Consume();
                return;
            }
            if (restart)
            {
                stats = PlayerStats{};
                cookingErrand = CookingErrand{};
                intro = StartingTutorial::SurvivalStart();
                TimeWeatherManager::Instance().Configure(TimeWeatherSettings{});
                welcomeActive = welcomeResin = welcomeStone = welcomeRepaired = welcomeComplete = false;
                animals.clear();
                inventory = Inventory{};
                inventory.UsePlayerLayout();
                inventory.GiveStarterMaterials();
                errandsCompleted = 0;
                guardCompleted = false;
            }
            const float carriedElapsed = world.elapsed;
            Generate(seed + 1u);
            craftingOpen = false;
            inventoryPage = 0;
            Enter(world);
            if (!restart)
            {
                world.elapsed = carriedElapsed;
                inventory.SetFreshnessContext(world.elapsed,
                                              TimeWeatherManager::Instance().Settings().secondsPerDay);
            }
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
    if (deathTimer <= 0 && intro.Active() && (intro.speaking || input.pressed['h']))
    {
        CpuScope tutorialScope(CpuMetric::StartingTutorial);
        intro.speaking = true;
        world.neckAction.Reset();
        MovePlayer(world, input, dt);
        world.camera = world.camera + (world.player - world.camera) * (1 - std::exp(-5.f * dt));
        if (input.pressed['e'] || input.pressed[' '] || input.pressed[13])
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
    infiniteWorld.SetTutorialGuidance(!intro.survivalMode && intro.Active());
    world.time += dt;
    world.elapsed += dt;
    {
        CpuScope fuel(CpuMetric::HomeBase);
        for (auto& facility : home.facilities)
        {
            facility.Burn(dt);
        }
        if (stats.health > 0 && deathTimer <= 0)
        {
            inventory.UpdateTorch(dt);
        }
    }
    syncFreshness();
    attackVisual = std::max(0.f, attackVisual - dt);
    hurtVisual = std::max(0.f, hurtVisual - dt);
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
            world.player = world.camera = {};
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
    inventory.UpdateProtection(dt, weather.temperatureCelsius, !weather.isNight, weather.raining);
    int hungerDamage = 0;
    if (!intro.Active())
    {
        CpuScope survivalScope(CpuMetric::Survival);
        hungerDamage = stats.survival.Update(dt, stats.health);
        stats.health -= hungerDamage;
        Profiler::Add(PerfCounter::HungerDamage, hungerDamage);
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
    if (!world.journal && humanInteractionTarget.empty())
        MovePlayer(world, input, dt);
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
                                                     stats.AddExperience(25);
                                                     DropMonsterReward(species, position);
                                                     Notify("독 피해로 몬스터 처치 · E로 전리품 줍기");
                                                 },
                                                 [this](MonsterSpecies species, bool rolling)
                                                 {
                                                     if (species == MonsterSpecies::Bee)
                                                         beeAttackSoundPending = true;
                                                     else if (species == MonsterSpecies::Scorpion)
                                                         scorpionAttackSoundPending = true;
                                                     else if (rolling)
                                                         pillbugRollSoundPending = true;
                                                     else
                                                         pillbugImpactSoundPending = true;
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
        if (world.journal && humanInteractionTarget.empty() && !cookingConfirmation && input.pressed['e'] &&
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
        if (intro.Active())
        {
            intro.Next();
            Notify("[개발자] " + materialsNotice);
            Profiler::Add(PerfCounter::TutorialTransitions);
            craftingOpen = false;
            world.journal = false;
            humanInteractionTarget.clear();
            input.Consume();
            return;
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
            Notify("[개발자] 수락한 퀘스트가 없습니다. E 또는 F로 먼저 수락하세요.");
        }
        Notify(notice + " · " + materialsNotice);
        input.Consume();
        return;
    }
#endif
    if (input.pressed['f'])
        AcceptGuardMission(world);



    if (input.pressed['e'])
    {
        if (!AdvanceResidentDialogue(world) &&
            (cookingConfirmation || input.sprintHeld || !EatSelectedFood()) && !RecoverLoot(world))
        {
            Interact(world);
        }
    }

    if (input.pressed['q'] && stats.potions > 0 && stats.health < stats.MaxHealth())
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
