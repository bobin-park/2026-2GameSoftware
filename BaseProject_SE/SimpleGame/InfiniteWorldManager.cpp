#include "stdafx.h"
#include "TreeHarvestRewards.h"
#include "InfiniteWorldManager.h"
#include "Profiler.h"
#include "NeckActionComponent.h"
#include "LegacyDenLayout.h"
#include "AnimalNPC.h"
#include "WorldManager.h"
#include "WorldDevelopment.h"
#include "HomeBase.h"
#include <algorithm>
#include <cmath>
#include <queue>
#include <limits>
#include <set>

namespace tutorial
{
constexpr float InfiniteWorldManager::TileSize;
constexpr float InfiniteWorldManager::ChunkSize;

namespace
{
std::uint32_t TileHash(std::uint32_t seed, int x, int z)
{
    std::uint32_t value = seed ^ (std::uint32_t(x) * 0x9e3779b9u) ^ (std::uint32_t(z) * 0x85ebca6bu);
    value ^= value >> 16;
    value *= 0x7feb352du;
    value ^= value >> 15;
    return value;
}

int ChunkDistance(ChunkCoordinate a, ChunkCoordinate b)
{
    return std::max(std::abs(a.x - b.x), std::abs(a.z - b.z));
}

ResourceItem BiomeResource(Biome biome, unsigned roll, bool exclusive)
{
    using Item = ResourceItem;
    // Six of ten entries are the biome's primary resources.
    static const Item desert[] = {Item::Clay,
                                  Item::Clay,
                                  Item::Clay,
                                  Item::Clay,
                                  Item::Stone,
                                  Item::Stone,
                                  Item::PlantFiber,
                                  Item::Wood,
                                  Item::Banana,
                                  Item::Mushroom};
    static const Item grassland[] = {Item::PlantFiber,
                                     Item::PlantFiber,
                                     Item::PlantFiber,
                                     Item::Mushroom,
                                     Item::Mushroom,
                                     Item::Mushroom,
                                     Item::Wood,
                                     Item::Stone,
                                     Item::Clay,
                                     Item::Banana};
    static const Item forest[] = {Item::Wood,
                                  Item::Wood,
                                  Item::Wood,
                                  Item::Wood,
                                  Item::Banana,
                                  Item::Banana,
                                  Item::Mushroom,
                                  Item::PlantFiber,
                                  Item::Stone,
                                  Item::Clay};
    const auto* items = biome == Biome::Desert ? desert : biome == Biome::Forest ? forest : grassland;
    return items[roll % (exclusive ? 6 : 10)];
}

bool ClearHumanPath(Vec3 from, Vec3 to, const SceneGraph& scene)
{
    int steps = std::max(1, int(std::ceil(Distance(from, to) / .35f)));
    for (int i = 0; i <= steps; ++i)
        if (scene.Blocks(from + (to - from) * (float(i) / steps)))
            return false;
    return true;
}
} // namespace

bool ChunkCoordinate::operator<(const ChunkCoordinate& other) const
{
    return x < other.x || (x == other.x && z < other.z);
}

ChunkCoordinate InfiniteWorldManager::Coordinate(Vec3 position)
{
    // Offset aligns streamed tiles exactly with the existing [-50,50) village grid.
    return {int(std::floor((position.x + 50) / ChunkSize)), int(std::floor((position.z + 50) / ChunkSize))};
}

bool InfiniteWorldManager::OutsideVillageMap(Vec3 p)
{
    constexpr float edge = GeneratedWorld::HalfSize;
    return p.x < -edge || p.x >= edge || p.z < -edge || p.z >= edge;
}

void InfiniteWorldManager::Reset(std::uint32_t value,
                                 bool lakes,
                                 bool variedLakes,
                                 bool biomeResources,
                                 bool exclusiveResources,
                                 bool lakeSeaweed,
                                 float maximumResourceOffset,
                                 bool desertOases,
                                 bool lakeSnails)
{
    seed = value;
    lakesEnabled = lakes;
    villagesEnabled = false;
    variedLakesEnabled = variedLakes;
    biomeResourcesEnabled = biomeResources;
    exclusiveResourcesEnabled = exclusiveResources;
    lakeSeaweedEnabled = lakeSeaweed;
    resourceScatter = maximumResourceOffset;
    desertOasesEnabled = desertOases;
    lakeSnailsEnabled = lakeSnails;
    active.clear();
    changed.clear();
    changedHumans.clear();
    villageEconomies.clear();
    recruitedHunterHomes.clear();
    seasonalBosses = {};
    bossAppearancePending = false;
    bossEntrances = {};
    bossSpawnScan = 0.f;
    residentBaseline = 0;
    spawnClock = 0.;
    nextSpawnScan = 0.;
    previousPlayer = direction = {};
    checkedNocturnalRegrowth = false;
}

const std::vector<Vec3>& InfiniteWorldManager::LakeOffsets(int shape)
{
    static const std::vector<Vec3> shapes[] = {{{}, {4, 0, 0}},
                                               {{}, {0, 0, 4}},
                                               {{}, {4, 0, 0}, {0, 0, 4}},
                                               {{}, {4, 0, 0}, {0, 0, 4}, {4, 0, 4}},
                                               {{}, {0, 0, 4}, {0, 0, 8}, {4, 0, 4}, {4, 0, 8}}};
    return shapes[shape];
}

Biome InfiniteWorldManager::BiomeForChunk(std::uint32_t worldSeed, ChunkCoordinate coordinate)
{
    // Jittered region centers form contiguous patches rather than independent noisy tiles.
    // Three chunks (96 world units) is the nominal region spacing; no persistent region cache.
    constexpr double regionSide = 3;
    const double px = (double(coordinate.x) + .5) / regionSide;
    const double pz = (double(coordinate.z) + .5) / regionSide;
    const int regionX = int(std::floor(px)), regionZ = int(std::floor(pz));
    double nearest = 1e30;
    Biome result = Biome::Grassland;
    for (int z = -1; z <= 1; ++z)
    {
        for (int x = -1; x <= 1; ++x)
        {
            const int sx = regionX + x, sz = regionZ + z;
            const auto jitterX = TileHash(worldSeed ^ 0x641bu, sx, sz);
            const auto jitterZ = TileHash(worldSeed ^ 0xa831u, sx, sz);
            const double dx = sx + .2 + .6 * (jitterX % 10000) / 9999. - px;
            const double dz = sz + .2 + .6 * (jitterZ % 10000) / 9999. - pz;
            const double distance = dx * dx + dz * dz;
            if (distance < nearest)
            {
                nearest = distance;
                // Independent biome hash avoids correlating region size with its category.
                result = BiomeFromRoll(TileHash(worldSeed ^ 0x7d91u, sx, sz));
            }
        }
    }
    return result;
}

bool InfiniteWorldManager::IsResourceTile(std::uint32_t seed, int tileX, int tileZ)
{
    return tileX % 2 != 0 && tileZ % 2 != 0 && TileHash(seed, tileX, tileZ) % 4 < 2;
}

Vec3 InfiniteWorldManager::ResourceOffset(std::uint32_t seed, int tileX, int tileZ, float maximumOffset)
{
    const auto roll = TileHash(seed ^ 0x761a934bu, tileX, tileZ);
    return {(float(roll & 255u) / 255.f - .5f) * (2.f * maximumOffset),
            0,
            (float((roll >> 8) & 255u) / 255.f - .5f) * (2.f * maximumOffset)};
}

Color InfiniteWorldManager::GroundColor(std::uint32_t seed, ChunkCoordinate coordinate, Biome biome)
{
    const float shade = float(TileHash(seed, coordinate.x, coordinate.z) % 100) / 100.f;
    switch (biome)
    {
    case Biome::Desert:
        return {.67f + .05f * shade, .53f + .05f * shade, .30f + .04f * shade};
    case Biome::Forest:
        return {.25f + .04f * shade, .35f + .04f * shade, .20f + .03f * shade};
    default:
        return {.42f + .05f * shade, .52f + .05f * shade, .29f + .04f * shade};
    }
}

WorldChunk InfiniteWorldManager::Generate(ChunkCoordinate coordinate, bool countLoad, Season season) const
{
    CpuScope scope(CpuMetric::StreamGenerate);
    WorldChunk chunk;
    chunk.coordinate = coordinate;
    chunk.biome = BiomeForChunk(seed, coordinate);
    chunk.groundColor = GroundColor(seed, coordinate, chunk.biome);
    chunk.id = "stream/" + std::to_string(seed) + "/" + std::to_string(coordinate.x) + "/" +
               std::to_string(coordinate.z);
    for (int z = 0; z < TilesPerChunk; ++z)
        for (int x = 0; x < TilesPerChunk; ++x)
        {
            int tileX = coordinate.x * TilesPerChunk + x;
            int tileZ = coordinate.z * TilesPerChunk + z;
            Vec3 center{-48.f + tileX * TileSize, 0, -48.f + tileZ * TileSize};
            if (!OutsideVillageMap(center))
                continue;
            chunk.tiles.push_back(center);
            // One seed-stable arena only; no tile/connection/ID numbering changes.
            if (LegacyDenLayout::Reserved(seed, center))
            {
                const std::string resourceId =
                    chunk.id + "/resource/" + std::to_string(z * TilesPerChunk + x);
                if (!changed.count(resourceId))
                {
                    continue;
                }
            }
            const bool seasonalSite = lakeSnailsEnabled && tileX % 2 != 0 && tileZ % 2 != 0;
            if (!IsResourceTile(seed, tileX, tileZ) && !seasonalSite)
            {
                continue;
            }
            std::uint32_t hash = TileHash(seed, tileX, tileZ);
            // Additional resources occupy previously empty odd cells; legacy IDs and corridor cells stay
            // intact.
            if (hash % 4 == 1)
            {
                const auto item = static_cast<ResourceItem>(int(ResourceItem::PlantFiber) + (hash / 8) % 5);
                const std::string id = chunk.id + "/resource/" + std::to_string(z * TilesPerChunk + x);
                const auto saved = changed.find(id);
                HarvestableObject harvest(item, center + Vec3{0, .5f, 0});
                HarvestableObject value = saved == changed.end() ? harvest : saved->second;
                value.RetireLegacyDropNode();
                chunk.resources.push_back({id, BasicResourceKind::Tree, value});
                continue;
            }
            auto kind = static_cast<BasicResourceKind>((hash / 4) % 3);
            ResourceItem item = kind == BasicResourceKind::Rock   ? ResourceItem::Stone
                                : kind == BasicResourceKind::Tree ? ResourceItem::Wood
                                                                  : ResourceItem::Banana;
            Vec3 target = center + Vec3{0, kind == BasicResourceKind::FruitTree ? 2.4f : .8f, 0};
            std::string id = chunk.id + "/resource/" + std::to_string(z * TilesPerChunk + x);
            auto saved = changed.find(id);
            HarvestableObject harvest(item, target);
            chunk.resources.push_back({id, kind, saved == changed.end() ? harvest : saved->second});
        }
    const auto lakeRoll = TileHash(seed ^ 0x9c3d27u, coordinate.x, coordinate.z);
    const bool oasis = desertOasesEnabled && chunk.biome == Biome::Desert;
    if (lakesEnabled && lakeRoll % 100 < (oasis ? 80u : 44u))
    {
        for (int i = 0; i < 9; ++i)
        {
            const int slot = (int(lakeRoll / 100 % 9) + i) % 9;
            const int x = coordinate.x * TilesPerChunk + 1 + 2 * (slot % 3);
            const int z = coordinate.z * TilesPerChunk + 1 + 2 * (slot / 3);
            const Vec3 center{-48.f + x * TileSize, 0, -48.f + z * TileSize};
            if (std::max(std::abs(center.x), std::abs(center.z)) < 56 || IsResourceTile(seed, x, z) ||
                LegacyDenLayout::Reserved(seed, center))
            {
                continue;
            }
            if (variedLakesEnabled)
            {
                const int firstShape = oasis ? 3 : 0;
                const int shapeCount = 5 - firstShape;
                for (int variant = 0; variant < shapeCount; ++variant)
                {
                    const int shape = firstShape + (int(lakeRoll / 900 % shapeCount) + variant) % shapeCount;
                    bool fits = true;
                    for (Vec3 offset : LakeOffsets(shape))
                    {
                        const Vec3 tile = center + offset;
                        const int tx = x + int(offset.x / TileSize);
                        const int tz = z + int(offset.z / TileSize);
                        if (tx >= (coordinate.x + 1) * TilesPerChunk - 1 ||
                            tz >= (coordinate.z + 1) * TilesPerChunk - 1 || !OutsideVillageMap(tile) ||
                            IsResourceTile(seed, tx, tz) || LegacyDenLayout::Reserved(seed, tile))
                        {
                            fits = false;
                            break;
                        }
                    }
                    if (fits)
                    {
                        chunk.lakeCenter = center;
                        chunk.lakeShape = shape;
                        break;
                    }
                }
                if (chunk.lakeShape >= 0)
                {
                    break;
                }
                continue;
            }
            chunk.lakeCenter = center;
            chunk.lakeRadius = 2.1f + .2f * float(lakeRoll / 900 % 4);
            break;
        }
    }
    if (biomeResourcesEnabled)
    {
        for (auto& resource : chunk.resources)
        {
            const int slot = std::stoi(resource.id.substr(resource.id.find_last_of('/') + 1));
            const int x = coordinate.x * TilesPerChunk + slot % TilesPerChunk;
            const int z = coordinate.z * TilesPerChunk + slot / TilesPerChunk;
            Vec3 position{-48.f + x * TileSize, 0, -48.f + z * TileSize};
            const auto roll = TileHash(seed ^ 0x19ea7u, x, z);
            auto item = BiomeResource(chunk.biome, roll, exclusiveResourcesEnabled);
            if (oasis && roll % 5 == 0)
            {
                item = ResourceItem::Coconut;
            }
            if (chunk.lakeShape >= 0 && item != ResourceItem::Coconut)
            {
                const auto& offsets = LakeOffsets(chunk.lakeShape);
                const auto water =
                    std::find_if(offsets.begin(),
                                 offsets.end(),
                                 [&](Vec3 offset)
                                 {
                                     return Distance(position, chunk.lakeCenter + offset) <= TileSize;
                                 });
                if (water != offsets.end())
                {
                    const ResourceItem shore[] = {ResourceItem::Seaweed,
                                                  ResourceItem::Seaweed,
                                                  ResourceItem::Clay,
                                                  ResourceItem::Clay,
                                                  ResourceItem::Snail,
                                                  ResourceItem::Mushroom};
                    item = shore[roll % 6];
                    if ((lakeSeaweedEnabled && item == ResourceItem::Seaweed) ||
                        (lakeSnailsEnabled && item == ResourceItem::Snail))
                    {
                        const Vec3 center = chunk.lakeCenter + *water;
                        position = center + (position - center) * .325f;
                    }
                }
            }
            const bool fruitTree = item == ResourceItem::Banana || item == ResourceItem::Coconut;
            const bool inWater = (lakeSeaweedEnabled && item == ResourceItem::Seaweed) ||
                                 (lakeSnailsEnabled && item == ResourceItem::Snail);
            resource.kind = item == ResourceItem::Stone ? BasicResourceKind::Rock
                            : fruitTree                 ? BasicResourceKind::FruitTree
                                                        : BasicResourceKind::Tree;
            position.y = item == ResourceItem::Coconut ? 3.4f : fruitTree ? 2.4f : inWater ? -.05f : .5f;
            if (!changed.count(resource.id))
            {
                if (resourceScatter > 0 && item != ResourceItem::Seaweed && !inWater)
                {
                    position = position + ResourceOffset(seed, x, z, resourceScatter);
                }
                resource.harvest = HarvestableObject(item, position);
                if (countLoad && season == Season::Winter)
                {
                    resource.harvest.ClearFruit();
                }
            }
        }
    }
    if (villagesEnabled)
    {
        GenerateVillage(chunk);
    }
    const auto looseRoll = TileHash(seed ^ 0x4b0d39u, coordinate.x, coordinate.z);
    if (villagesEnabled && looseRoll % 100 < 10)
    {
        for (size_t offset = 0; offset < chunk.tiles.size(); ++offset)
        {
            const auto point = chunk.tiles[(looseRoll / 100 + offset) % chunk.tiles.size()];
            const bool wet = chunk.lakeShape >= 0 &&
                std::any_of(LakeOffsets(chunk.lakeShape).begin(), LakeOffsets(chunk.lakeShape).end(),
                    [&](Vec3 lake) { return Distance(point, chunk.lakeCenter + lake) < TileSize; });
            const int tileX = static_cast<int>(std::lround((point.x + 48.f) / TileSize));
            const int tileZ = static_cast<int>(std::lround((point.z + 48.f) / TileSize));
            if ((tileX % 2 == 0) == (tileZ % 2 == 0) || wet || LegacyDenLayout::Reserved(seed, point) || chunk.village.Blocks(point, 1.7f, 10) ||
                (chunk.lakeRadius > 0 && Distance(point, chunk.lakeCenter) < chunk.lakeRadius + 1.f) ||
                std::any_of(chunk.resources.begin(), chunk.resources.end(), [&](const auto& resource)
                {
                    return Distance(point, resource.harvest.position) < 2.5f;
                }))
            {
                continue;
            }
            const bool wood = (looseRoll / 100) % 2 != 0;
            const auto id = chunk.id + "/resource/64";
            const auto saved = changed.find(id);
            const HarvestableObject harvest(wood ? ResourceItem::Wood : ResourceItem::Stone, point);
            chunk.resources.push_back({id, wood ? BasicResourceKind::Tree : BasicResourceKind::Rock,
                                       saved == changed.end() ? harvest : saved->second, true});
            break;
        }
    }
    if (lakeSnailsEnabled && countLoad)
    {
        chunk.resources.erase(std::remove_if(chunk.resources.begin(), chunk.resources.end(),
            [&](const StreamResource& resource)
            {
                if (resource.loose || changed.count(resource.id))
                {
                    return false;
                }
                const int slot = std::stoi(resource.id.substr(resource.id.find_last_of('/') + 1));
                const int x = coordinate.x * TilesPerChunk + slot % TilesPerChunk;
                const int z = coordinate.z * TilesPerChunk + slot / TilesPerChunk;
                const bool baseline = IsResourceTile(seed, x, z);
                const unsigned percent = ResourceSeasonPercent(resource.harvest.Item(), season);
                const unsigned chance = baseline ? std::min(100u, percent) : percent - std::min(100u, percent);
                return TileHash(seed ^ 0x60ba18u, x, z) % 100 >= chance ||
                       (!baseline && !resource.harvest.Aquatic() &&
                        chunk.lakeShape >= 0 && std::any_of(LakeOffsets(chunk.lakeShape).begin(),
                            LakeOffsets(chunk.lakeShape).end(), [&](Vec3 offset)
                            {
                                return Distance(resource.harvest.position, chunk.lakeCenter + offset) < TileSize * .75f;
                            }));
            }), chunk.resources.end());
    }
    if (lakeSnailsEnabled && chunk.biome == Biome::Grassland)
    {
        constexpr int sites = 16;
        const unsigned first = TileHash(seed ^ 0x9b32du, coordinate.x, coordinate.z) % sites;
        for (int offset = 0; offset < sites; ++offset)
        {
            const int slot = (first + offset) % sites;
            const int localX = 2 * (slot % 4);
            const int localZ = 2 * (slot / 4);
            Vec3 point{-48.f + (coordinate.x * TilesPerChunk + localX) * TileSize,
                       0.f, -48.f + (coordinate.z * TilesPerChunk + localZ) * TileSize};
            if (!OutsideVillageMap(point) || LegacyDenLayout::Reserved(seed, point) ||
                (chunk.lakeRadius > 0 && Distance(point, chunk.lakeCenter) <= chunk.lakeRadius + 1.f))
            {
                continue;
            }
            if (chunk.lakeShape >= 0)
            {
                const auto& lake = LakeOffsets(chunk.lakeShape);
                if (std::any_of(lake.begin(), lake.end(), [&](Vec3 offset)
                    { return Distance(point, chunk.lakeCenter + offset) < TileSize * .75f; }))
                {
                    continue;
                }
            }
            const auto id = chunk.id + "/resource/" + std::to_string(localZ * TilesPerChunk + localX);
            const auto saved = changed.find(id);
            chunk.resources.push_back({id, BasicResourceKind::Tree,
                saved == changed.end() ? HarvestableObject(ResourceItem::NightFlower, point) : saved->second});
            break;
        }
    }
    std::vector<Vec3> humanSites;
    for (Vec3 tile : chunk.tiles)
        if ((std::abs(tile.x) >= 58 || std::abs(tile.z) >= 58) &&
            int(std::round((tile.x + 48) / TileSize)) % 2 == 0 &&
            int(std::round((tile.z + 48) / TileSize)) % 2 == 0)
        {
            const auto& offsets = chunk.lakeShape >= 0 ? LakeOffsets(chunk.lakeShape) : LakeOffsets(0);
            if (chunk.lakeShape < 0 || std::none_of(
                                           offsets.begin(),
                                           offsets.end(),
                                           [&](Vec3 offset)
                                           {
                                               return Distance(tile, chunk.lakeCenter + offset) < 1.f;
                                           }))
            {
                humanSites.push_back(tile);
            }
        }
    if (!humanSites.empty())
    {
        HumanNPC npc;
        npc.id = chunk.id + "/human/0";
        npc.random = TileHash(seed ^ 0x17a9u, coordinate.x, coordinate.z);
        npc.role = HumanRole::Hunter;
        Vec3 spawn = humanSites[npc.random % humanSites.size()];
        float bestAnchor = 12.f;
        for (size_t offset = 0; offset < humanSites.size(); ++offset)
        {
            const Vec3 site = humanSites[(npc.random + offset) % humanSites.size()];
            if (chunk.lakeRadius > 0.f && Distance(site, chunk.lakeCenter) < chunk.lakeRadius + 1.5f)
            {
                continue;
            }
            float anchor = 12.f;
            for (const auto& resource : chunk.resources)
            {
                if (!resource.loose && resource.harvest.BlocksMovement())
                {
                    anchor = std::min(anchor, Distance(site, resource.harvest.position));
                }
            }
            if (anchor < 2.f)
            {
                continue;
            }
            if (chunk.lakeRadius > 0.f || chunk.lakeShape >= 0)
            {
                anchor = std::min(anchor, Distance(site, chunk.lakeCenter));
            }
            if (anchor < bestAnchor)
            {
                bestAnchor = anchor;
                spawn = site;
            }
        }
        npc.home = npc.position = npc.goal = npc.waypoint = spawn;
        auto saved = changedHumans.find(npc.id);
        if (saved != changedHumans.end())
        {
            Vec3 home = npc.home;
            npc = saved->second;
            npc.home = npc.position = npc.goal = npc.waypoint = home;
            npc.state = npc.fear > 0 ? HumanState::Flee : HumanState::Wander;
            npc.routeTimer = 0;
        }
        // Legacy IDs and records preserve defeated enemies across old saves.
        // Derive species after restore; old human records cannot overwrite the home biome.
        npc.role = HumanRole::Hunter;
        npc.species = chunk.biome == Biome::Desert   ? MonsterSpecies::Scorpion
                      : chunk.biome == Biome::Forest ? MonsterSpecies::Pillbug
                                                     : MonsterSpecies::Bee;
        const int maxHealth = npc.MaxHealth();
        npc.health = saved == changedHumans.end() ? maxHealth : std::min(npc.health, maxHealth);
        npc.growth.CatchUp(GrowthBaseline(spawnClock), npc.health);
        npc.hitFlash = 0.f;
        npc.attackCooldown = 0.f;
        npc.attackProjectile = {};
        npc.stabsSinceShot = 0;
        npc.attackResident = -1;
        npc.attackMonster.clear();
        npc.forage = {};
        npc.patrolGoal = false;
        npc.rivalryStall = npc.rivalryRetry = 0.f;
        npc.pillbug = {};
        npc.venom = {};
        npc.moveStall = 0.f;
        npc.beeDeathRemaining = 0;
        npc.moving = false;
        npc.spawnPending = false;
        npc.fear = 0;
        npc.socialCooldown = 0;
        npc.state = HumanState::Wander;
        chunk.humans.push_back(npc);
    }
    // Alternating chunk centres are at least sqrt(2) * 32 units apart.
    if (!humanSites.empty() && (coordinate.x + coordinate.z) % 2 == 0)
    {
        const Vec3 site{-48.f + coordinate.x * ChunkSize + 4 * TileSize, 0,
                        -48.f + coordinate.z * ChunkSize + 4 * TileSize};
        const bool validSite = std::any_of(humanSites.begin(), humanSites.end(),
            [&](Vec3 point) { return Distance(point, site) < .01f; });
        if (validSite && !LegacyDenLayout::Reserved(seed, site) &&
            (chunk.humans.empty() || Distance(site, chunk.humans.front().home) >= 6.f))
        {
            HumanNPC resident;
            resident.id = chunk.id + "/human/1";
            const auto saved = changedHumans.find(resident.id);
            if (saved != changedHumans.end())
            {
                resident = saved->second;
            }
            resident.role = HumanRole::Civilian;
            resident.health = std::min(resident.health, resident.MaxHealth());
            resident.CatchUpResidentGrowth(GrowthBaseline(spawnClock));
            resident.forage = {};
            resident.home = resident.position = resident.goal = resident.waypoint = site;
            resident.random = TileHash(seed ^ 0x72d3u, coordinate.x, coordinate.z);
            if (!recruitedHunterHomes.count(resident.id))
            {
                chunk.humans.push_back(resident);
            }
        }
    }
    for (size_t i = 0; i < (chunk.village.houses.empty() ? 0 : StreamVillage::ResidentCount); ++i)
    {
        HumanNPC resident;
        resident.id = chunk.id + "/human/" + std::to_string(i + 2);
        const auto saved = changedHumans.find(resident.id);
        if (saved != changedHumans.end())
        {
            resident = saved->second;
        }
        resident.role = HumanRole::Civilian;
        resident.villageSlot = static_cast<int>(i);
        resident.facilityRest = {};
        resident.expedition = {};
        resident.facilityRest.cooldown = 4.f + static_cast<float>(i) * 2.f;
        resident.home = i < chunk.village.houses.size() ? chunk.village.houses[i] + Vec3{0, 0, 2.65f} :
                        chunk.village.center + (i == 6 ? Vec3{1.35f, 0, 0} :
                            Vec3{0, 0, i == StreamVillage::MayorSlot ? 1.35f : -1.35f});
        resident.position = resident.goal = resident.waypoint = resident.home;
        resident.random = TileHash(seed ^ (0x217bu + static_cast<unsigned>(i)), coordinate.x, coordinate.z);
        resident.forage = {};
        resident.health = saved == changedHumans.end() ? resident.MaxHealth() : std::min(resident.health, resident.MaxHealth());
        resident.CatchUpResidentGrowth(GrowthBaseline(spawnClock));
        chunk.humans.push_back(std::move(resident));
    }
    if (const auto* economy = VillageEconomyAt(coordinate))
    {
        for (size_t i = 0; i < economy->recruits.size(); ++i)
        {
            const auto saved = changedHumans.find(economy->recruits[i]);
            if (saved == changedHumans.end() || chunk.village.houses.empty())
            {
                continue;
            }
            HumanNPC resident = saved->second;
            resident.villageSlot = static_cast<int>(StreamVillage::ResidentCount + i);
            resident.home = chunk.village.houses[i % chunk.village.houses.size()] + Vec3{0, 0, 2.65f};
            resident.position = resident.goal = resident.waypoint = resident.home;
            resident.expedition = {};
            resident.facilityRest = {};
            resident.forage = {};
            resident.health = std::min(resident.health, resident.MaxHealth());
            resident.CatchUpResidentGrowth(GrowthBaseline(spawnClock));
            chunk.humans.push_back(std::move(resident));
        }
    }
    if (countLoad)
    {
        Profiler::Add(PerfCounter::StreamLoaded);
    }
    return chunk;
}

bool StreamVillage::Blocks(Vec3 point, float clearance, std::int64_t projects) const
{
    if (houses.empty())
    {
        return false;
    }
    const auto overlaps = [&](Vec3 position, float halfSize)
    {
        const auto delta = point - position;
        return std::abs(delta.x) < halfSize + clearance && std::abs(delta.z) < halfSize + clearance;
    };
    return overlaps(center, ChestHalfSize) || std::any_of(houses.begin(), houses.end(), [&](Vec3 house)
    {
        return overlaps(house, HouseHalfSize);
    }) || std::any_of(props.begin(), props.end(), [&](const auto& prop)
    {
        if (!prop.Active(projects))
        {
            return false;
        }
        const auto delta = point - prop.position;
        const bool turned = prop.yaw != 0.f;
        const float halfX = turned ? prop.collider.halfZ : prop.collider.halfX;
        const float halfZ = turned ? prop.collider.halfX : prop.collider.halfZ;
        return std::abs(delta.x) < halfX + clearance && std::abs(delta.z) < halfZ + clearance;
    });
}

void InfiniteWorldManager::GenerateVillage(WorldChunk& chunk) const
{
    // New worlds reserve at least two whole chunks between candidate village chunks.
    const int span = spacedVillageLayout ? 4 : 3;
    const auto region = [span](int coordinate)
    {
        return (coordinate - (coordinate % span + span) % span) / span;
    };
    const int regionX = region(chunk.coordinate.x);
    const int regionZ = region(chunk.coordinate.z);
    const auto roll = TileHash(seed ^ 0x2df326u, regionX, regionZ);
    if (chunk.tiles.size() != TilesPerChunk * TilesPerChunk ||
        chunk.coordinate.x != regionX * span + static_cast<int>(roll % 2) ||
        chunk.coordinate.z != regionZ * span + static_cast<int>((roll >> 1) % 2))
    {
        return;
    }

    const Vec3 middleTile = (chunk.tiles.front() + chunk.tiles.back()) * .5f;
    if (spacedVillageLayout &&
        std::max(std::abs(middleTile.x), std::abs(middleTile.z)) < GeneratedWorld::HalfSize + ChunkSize)
    {
        return;
    }

    const auto dryGround = [&](Vec3 point, float margin)
    {
        if (LegacyDenLayout::Reserved(seed, point) ||
            (chunk.lakeRadius > 0 && Distance(point, chunk.lakeCenter) < chunk.lakeRadius + margin))
        {
            return false;
        }
        if (chunk.lakeShape >= 0)
        {
            const auto& offsets = LakeOffsets(chunk.lakeShape);
            if (std::any_of(offsets.begin(), offsets.end(), [&](Vec3 offset)
            {
                const auto delta = point - (chunk.lakeCenter + offset);
                return std::abs(delta.x) < TileSize * .5f + margin &&
                       std::abs(delta.z) < TileSize * .5f + margin;
            }))
            {
                return false;
            }
        }
        return true;
    };
    const auto clear = [&](Vec3 point, float margin)
    {
        return dryGround(point, margin) &&
               std::none_of(chunk.resources.begin(), chunk.resources.end(), [&](const auto& resource)
        {
            const auto delta = point - resource.harvest.position;
            return std::abs(delta.x) < margin + .7f && std::abs(delta.z) < margin + .7f;
        });
    };

    constexpr int plots = 12;
    constexpr size_t houseCount = 4;
    std::vector<Vec3> houses;
    houses.reserve(houseCount);
    Vec3 middle{};
    constexpr float houseLimit = (StreamVillage::InitialPavingRadius + .5f) * StreamVillage::PavingStep -
                                 WorldDevelopment::VillageHouseBoundaryMargin;
    const auto insideVillage = [&](Vec3 point)
    {
        const auto offset = point - middleTile;
        return std::abs(offset.x) <= houseLimit && std::abs(offset.z) <= houseLimit;
    };
    for (int i = 0; i < plots && houses.size() < houseCount; ++i)
    {
        const int plot = static_cast<int>((roll / 4 + i) % plots);
        const int x = 1 + 2 * (plot % 4);
        const int z = 1 + 2 * (plot / 4);
        const Vec3 house = chunk.tiles[z * TilesPerChunk + x];
        const Vec3 door = house + Vec3{0, 0, 2.65f};
        if (insideVillage(house) && clear(house, 2.f) && clear(door, .55f))
        {
            houses.push_back(house);
            middle = middle + house;
        }
    }
    // Where a lake or resources occupy the usual lots, also try interior side lots.
    constexpr int sideLots = 36;
    for (int i = 0; i < sideLots && houses.size() < houseCount; ++i)
    {
        const int plot = static_cast<int>((roll / 16 + i) % sideLots);
        const int x = 1 + plot % 6;
        const int z = 1 + plot / 6;
        if (x == 4 || z == 4)
        {
            continue;
        }
        const Vec3 house = chunk.tiles[z * TilesPerChunk + x];
        const bool overlaps = std::any_of(houses.begin(), houses.end(), [&](Vec3 other)
        {
            const auto delta = house - other;
            return std::abs(delta.x) < 4.4f && std::abs(delta.z) < 6.2f;
        });
        if (!overlaps && insideVillage(house) && clear(house, 2.f) && clear(house + Vec3{0, 0, 2.65f}, .55f))
        {
            houses.push_back(house);
            middle = middle + house;
        }
    }
    if (houses.size() != houseCount)
    {
        return;
    }

    middle = middle * (1.f / houseCount);
    float closest = std::numeric_limits<float>::max();
    for (int z = 2; z <= 6; z += 2)
    {
        for (int x = 2; x <= 6; x += 2)
        {
            const Vec3 point = chunk.tiles[z * TilesPerChunk + x];
            const float distance = Distance(middle, point);
            const bool overlapsHouse = std::any_of(houses.begin(), houses.end(), [&](Vec3 house)
            {
                return Distance(point, house) < 3.8f || Distance(point, house + Vec3{0, 0, 2.65f}) < 1.25f;
            });
            if (!overlapsHouse && distance < closest && clear(point, .9f))
            {
                closest = distance;
                chunk.village.center = point;
            }
        }
    }
    if (closest == std::numeric_limits<float>::max())
    {
        return;
    }
    auto& village = chunk.village;
    village.houses = std::move(houses);
    using Kind = StreamVillage::Facility;
    const auto plot = [&](Kind kind, Vec3 desired, float scale, ActorCollider bounds, int stage)
    {
        float nearest = std::numeric_limits<float>::max();
        Vec3 chosen{};
        const float radius = std::max(bounds.halfX, bounds.halfZ);
        for (int z = 1; z < TilesPerChunk - 1; ++z)
        {
            for (int x = 1; x < TilesPerChunk - 1; ++x)
            {
                const Vec3 point = chunk.tiles[z * TilesPerChunk + x];
                const float distance = Distance(desired, point);
                if (distance < nearest && (kind != Kind::House || insideVillage(point)) && clear(point, radius) &&
                    !village.Blocks(point, radius + .55f, WorldDevelopment::VillageGardenStage) &&
                    std::none_of(village.houses.begin(), village.houses.end(), [&](Vec3 house)
                    {
                        return Distance(point, house + Vec3{0, 0, 2.65f}) < radius + 1.4f;
                    }))
                {
                    nearest = distance;
                    chosen = point;
                }
            }
        }
        if (nearest < std::numeric_limits<float>::max())
        {
            village.props.push_back({kind, chosen, scale, 0, stage, bounds});
        }
    };
    const auto sized = [&](Kind kind, Vec3 desired, const FurnitureDimensions& dimensions, int stage)
    {
        const auto bounds = dimensions.HalfSize();
        plot(kind, desired, dimensions.scale, {bounds.x, bounds.z, false}, stage);
    };
    const auto center = village.center;
    const auto middleOfChunk = middleTile;
    sized(Kind::Fire, center + Vec3{0, 0, 4.f}, SurvivalFacilitySize(FacilityKind::Campfire), 1);
    sized(Kind::Rack, center + Vec3{-5.f, 0, -4.f}, SurvivalFacilitySize(FacilityKind::DryingRack), 2);
    sized(Kind::Shelf, center + Vec3{5.f, 0, -4.f}, FurnitureSize(ResourceItem::WoodenShelf), 4);
    sized(Kind::Chair, center + Vec3{0, 0, 7.f}, FurnitureSize(ResourceItem::RockingChair), 5);
    plot(Kind::Lantern, middleOfChunk + Vec3{-10.f, 0, 0}, 1.65f, {.27f, .27f, false}, 6);
    plot(Kind::Lantern, middleOfChunk + Vec3{10.f, 0, 0}, 1.65f, {.27f, .27f, false}, 6);
    plot(Kind::House, middleOfChunk + Vec3{0, 0, -8.f}, StreamVillage::HouseRenderSize,
         {StreamVillage::HouseHalfSize, StreamVillage::HouseHalfSize, false},
         WorldDevelopment::VillageExpansionStage);
    sized(Kind::Garden, center + Vec3{6.f, 0, 6.f}, SurvivalFacilitySize(FacilityKind::Garden),
          WorldDevelopment::VillageGardenStage);
    plot(Kind::Bucket, center + Vec3{7.f, 0, 6.f}, .9f, {.38f, .33f, false},
         WorldDevelopment::VillageGardenStage);

    constexpr int step = StreamVillage::PavingStep;
    constexpr int radius = StreamVillage::ExpandedPavingRadius;
    constexpr float edge = (radius + .5f) * step;
    const auto addFence = [&](Vec3 point, Vec3 along, Vec3 inward, float yaw)
    {
        const Vec3 ground = point + inward * .1f;
        constexpr float halfSpan = .5f * StreamVillage::PavingStep;
        if (dryGround(ground, 0.f) &&
            dryGround(ground - along * (halfSpan - .01f), 0.f) &&
            dryGround(ground + along * (halfSpan - .01f), 0.f))
        {
            village.props.push_back({Kind::Fence, point, halfSpan, yaw,
                                     WorldDevelopment::VillageFenceStage, {halfSpan, .14f, false}});
        }
    };
    // Fence segments sit on the edge of the same grid as the paving.
    // Leave a centered passage, with equal clearances on both sides.
    for (float side : {-1.f, 1.f})
    {
        for (int slot = -radius; slot <= radius; ++slot)
        {
            if (std::abs(slot) <= 1)
            {
                continue;
            }
            const float offset = static_cast<float>(slot * step);
            addFence(middleOfChunk + Vec3{offset, 0, side * edge}, {1, 0, 0}, {0, 0, -side}, 0.f);
            addFence(middleOfChunk + Vec3{side * edge, 0, offset}, {0, 0, 1}, {-side, 0, 0}, 1.5707963f);
        }
    }

    for (int z = -radius; z <= radius; ++z)
    {
        for (int x = -radius; x <= radius; ++x)
        {
            const Vec3 point = middleOfChunk + Vec3{float(step * x), .02f, float(step * z)};
            if (dryGround(point, 0.f))
            {
                village.paving.push_back(point);
            }
        }
    }
}

const StreamVillageEconomy* InfiniteWorldManager::VillageEconomyAt(ChunkCoordinate coordinate) const
{
    const auto found = villageEconomies.find(coordinate);
    return found == villageEconomies.end() ? nullptr : &found->second;
}

void InfiniteWorldManager::SyncVillageFacilities(const WorldChunk& chunk, SceneGraph& scene) const
{
    const auto* economy = VillageEconomyAt(chunk.coordinate);
    const auto* parent = scene.Find(chunk.id);
    if (!economy || !parent)
    {
        return;
    }
    const ActorId parentId = parent->Id();
    for (size_t i = 0; i < chunk.village.props.size(); ++i)
    {
        const auto& prop = chunk.village.props[i];
        const auto name = chunk.id + "/village/prop/" + std::to_string(i);
        if (prop.Active(economy->funds.fundedProjects))
        {
            auto& actor = scene.Ensure(name, parentId, prop.position);
            scene.SetWorldYaw(actor.Id(), prop.yaw);
            scene.SetCollider(actor.Id(), prop.collider);
            actor.SetActive(true);
        }
        else if (auto* actor = scene.Find(name))
        {
            actor->SetActive(false);
        }
    }
}

void InfiniteWorldManager::GrantVillageDebugLevels(SceneGraph& scene)
{
    for (const auto& entry : active)
    {
        if (!entry.second.village.houses.empty())
        {
            villageEconomies[entry.first].funds.GrantDebugLevels();
            SyncVillageFacilities(entry.second, scene);
        }
    }
}

void InfiniteWorldManager::Attach(WorldChunk& chunk, SceneGraph& scene, ActorId root)
{
    if (scene.WasDestroyed(chunk.id))
        return;
    Actor& parent = scene.Ensure(chunk.id, root);
    if (!chunk.village.houses.empty())
    {
        const auto chest = chunk.id + "/village/chest";
        if (!scene.Find(chest))
        {
            auto& actor = scene.Ensure(chest, parent.Id(), chunk.village.center);
            scene.SetCollider(actor.Id(), {StreamVillage::ChestHalfSize, StreamVillage::ChestHalfSize, false});
            for (size_t i = 0; i < chunk.village.houses.size(); ++i)
            {
                auto& house = scene.Ensure(chunk.id + "/village/house/" + std::to_string(i), parent.Id(),
                                           chunk.village.houses[i]);
                scene.SetCollider(house.Id(), {StreamVillage::HouseHalfSize, StreamVillage::HouseHalfSize, false});
            }
        }
    }
    SyncVillageFacilities(chunk, scene);
    if (chunk.lakeShape >= 0 && !scene.Find(chunk.id + "/lake"))
    {
        Actor& lake = scene.Ensure(chunk.id + "/lake", parent.Id());
        scene.SetWorldPosition(lake.Id(), chunk.lakeCenter);
        const ActorId lakeId = lake.Id();
        int index = 0;
        for (Vec3 offset : LakeOffsets(chunk.lakeShape))
        {
            Actor& cell = scene.Ensure(chunk.id + "/lake/" + std::to_string(index++), lakeId);
            scene.SetWorldPosition(cell.Id(), chunk.lakeCenter + offset);
            scene.SetCollider(cell.Id(), {2, 2, false});
        }
    }
    if (chunk.lakeRadius > 0 && !scene.Find(chunk.id + "/lake"))
    {
        Actor& lake = scene.Ensure(chunk.id + "/lake", parent.Id());
        scene.SetWorldPosition(lake.Id(), chunk.lakeCenter);
        scene.SetCollider(lake.Id(), {chunk.lakeRadius, chunk.lakeRadius, true});
    }
    for (auto& npc : chunk.humans)
    {
        if (scene.WasDestroyed(npc.id))
            continue;
        Actor* actor = scene.Find(npc.id);
        if (!actor)
        {
            actor = &scene.Ensure(npc.id, parent.Id());
            scene.SetWorldPosition(actor->Id(), npc.position);
            scene.SetWorldYaw(actor->Id(), npc.yaw);
            actor->SetActive(npc.health > 0);
        }
        npc.position = scene.WorldPosition(actor->Id());
    }
    for (auto& resource : chunk.resources)
    {
        if (scene.WasDestroyed(resource.id))
            continue;
        Actor* actor = scene.Find(resource.id);
        if (!actor)
        {
            actor = &scene.Ensure(resource.id, parent.Id());
            scene.SetWorldPosition(actor->Id(), resource.harvest.position);
            if (resource.harvest.Depleted() && !resource.harvest.KeepsTree() &&
                !resource.harvest.Nocturnal())
            {
                actor->SetActive(false);
            }
            if (!resource.loose && resource.harvest.BlocksMovement())
            {
                scene.SetCollider(actor->Id(), {.65f, .65f, true});
            }
        }
        resource.harvest.position = scene.WorldPosition(actor->Id());
    }
}

void InfiniteWorldManager::Suspend(SceneGraph& scene)
{
    for (const auto& entry : active)
    {
        if (const Actor* actor = scene.Find(entry.second.id))
        {
            scene.Destroy(actor->Id(), false);
        }
        Profiler::Add(PerfCounter::StreamUnloaded);
    }
    active.clear();
    previousPlayer = {};
    direction = {};
}

void InfiniteWorldManager::ScheduleMonsterRespawn(HumanNPC& npc)
{
    if (!npc.seasonalBoss && !npc.bossMinion)
    {
        if (npc.role == HumanRole::Hunter && npc.respawnAt < 0. &&
            (npc.species == MonsterSpecies::Bee || npc.species == MonsterSpecies::Scorpion))
        {
            auto& record = seasonalBosses[npc.species == MonsterSpecies::Bee ? 0 : 1];
            record.kills = std::min<unsigned>(BossArrivalKills, record.kills + 1);
        }
        npc.respawnAt = spawnClock + TimeWeatherManager::Instance().Settings().secondsPerDay;
    }
}

std::int64_t InfiniteWorldManager::GrowthBaseline(double elapsed) const
{
    // One ordinary work reward per completed world day.
    const double days = std::floor(std::max(0., elapsed) /
        std::max(1., TimeWeatherManager::Instance().Settings().secondsPerDay));
    const auto passive = days * 8. >= static_cast<double>(WorldDevelopment::ActorGrowth::ExperienceStorageLimit)
        ? WorldDevelopment::ActorGrowth::ExperienceStorageLimit : static_cast<std::int64_t>(days * 8.);
    return std::max(passive, residentBaseline);
}

void InfiniteWorldManager::RespawnMonsters(Vec3 player, SceneGraph& scene)
{
    if (spawnClock < nextSpawnScan)
    {
        return;
    }
    nextSpawnScan = spawnClock + .25;
    int remaining = 2;
    for (auto& entry : active)
    {
        for (auto& npc : entry.second.humans)
        {
            if (npc.role == HumanRole::Civilian)
            {
                npc.CatchUpResidentGrowth(GrowthBaseline(spawnClock));
            }
            else if (!npc.seasonalBoss && !npc.bossMinion)
            {
                npc.growth.CatchUp(GrowthBaseline(spawnClock), npc.health);
            }
            if (npc.role == HumanRole::Civilian && npc.villageSlot >= 0 && npc.health <= 0)
            {
                continue;
            }
            if (!npc.spawnPending && (npc.health > 0 || npc.respawnAt < 0. || npc.respawnAt > spawnClock))
            {
                continue;
            }
            auto* actor = scene.Find(npc.id);
            if (!actor || scene.WasDestroyed(npc.id))
            {
                continue;
            }
            Vec3 spawn = npc.home;
            const auto safe = [&](Vec3 point)
            {
                return OutsideVillageMap(point) && Distance(player, point) >= 12.f &&
                       !scene.Blocks(point, .45f);
            };
            if (!safe(spawn))
            {
                // Proximity alone defers the spawn. A blocked anchor may use a nearby ground tile.
                if (Distance(player, spawn) < 12.f)
                {
                    continue;
                }
                const auto& tiles = entry.second.tiles;
                const auto fallback = std::find_if(tiles.begin(), tiles.end(), [&](Vec3 point)
                {
                    return Distance(point, npc.home) <= 8.f && safe(point);
                });
                if (fallback == tiles.end())
                {
                    continue;
                }
                spawn = *fallback;
            }
            const bool returning = !npc.spawnPending;
            npc.spawnPending = false;
            if (returning)
            {
                npc.growth = {};
                if (!npc.seasonalBoss && !npc.bossMinion)
                    npc.growth.CatchUp(GrowthBaseline(spawnClock), npc.health);
                npc.lastForageDay = -1;
                npc.health = npc.MaxHealth();
            }
            npc.position = npc.goal = npc.waypoint = spawn;
            npc.hitFlash = npc.beeDeathRemaining = npc.attackCooldown = npc.routeTimer = npc.decisionTimer = 0.f;
            npc.attackProjectile = {};
            npc.stabsSinceShot = 0;
            npc.moveStall = 0.f;
            npc.attackResident = -1;
            npc.attackMonster.clear();
            npc.retaliateAgainst.clear();
            npc.retaliationCooldown = 0.f;
            npc.forage = {};
            npc.patrolGoal = false;
            npc.rivalryStall = npc.rivalryRetry = 0.f;
            npc.state = HumanState::Wander;
            npc.pillbug = {};
            npc.venom = {};
            npc.respawnAt = -1.;
            scene.SetWorldPosition(actor->Id(), spawn);
            actor->SetActive(true);
            if (returning)
            {
                ++npc.spawnGeneration;
                changedHumans[npc.id] = npc;
            }
            if (--remaining == 0)
            {
                return;
            }
        }
    }
}

void InfiniteWorldManager::Update(Vec3 player, SceneGraph& scene, ActorId root, Season season, double elapsed)
{
    CpuScope scope(CpuMetric::StreamUpdate);
    if (!std::isfinite(player.x) || !std::isfinite(player.z))
        return;
    spawnClock = std::max(spawnClock, elapsed);
    Vec3 movement = player - previousPlayer;
    previousPlayer = player;
    if (Distance(movement, {}) > .001f)
        direction = movement * (1.f / Distance(movement, {}));
    ChunkCoordinate center = Coordinate(player);
    ChunkCoordinate ahead = Coordinate(player + direction * (ChunkSize * 2));
    std::set<ChunkCoordinate> wanted;
    for (int z = -2; z <= 2; ++z)
        for (int x = -2; x <= 2; ++x)
            wanted.insert({center.x + x, center.z + z});
    for (int z = -1; z <= 1; ++z)
        for (int x = -1; x <= 1; ++x)
            wanted.insert({ahead.x + x, ahead.z + z});

    for (auto it = active.begin(); it != active.end();)
    {
        if (it->second.id != "debug-boss-arena" && ChunkDistance(it->first, center) > 3 && !wanted.count(it->first))
        {
            if (Actor* actor = scene.Find(it->second.id))
                scene.Destroy(actor->Id(), false); // Eviction is not an intentional gameplay deletion.
            it = active.erase(it);
            Profiler::Add(PerfCounter::StreamUnloaded);
        }
        else
            ++it;
    }
    std::vector<ChunkCoordinate> missing;
    for (auto key : wanted)
        if (!active.count(key))
            missing.push_back(key);
    std::stable_sort(missing.begin(),
                     missing.end(),
                     [&](ChunkCoordinate a, ChunkCoordinate b)
                     {
                         int da = ChunkDistance(a, center), db = ChunkDistance(b, center);
                         if (da != db)
                             return da < db;
                         return ChunkDistance(a, ahead) < ChunkDistance(b, ahead);
                     });
    // Bound generation and Actor attachment work, not just the number of resident chunks.
    for (size_t i = 0; i < std::min<size_t>(2, missing.size()); ++i)
    {
        auto inserted = active.emplace(missing[i], Generate(missing[i], true, season));
        Attach(inserted.first->second, scene, root);
        for (auto& npc : inserted.first->second.humans)
        {
            if (npc.role == HumanRole::Hunter && npc.health > 0 &&
                (Distance(player, npc.home) < 12.f || scene.Blocks(npc.home, .45f)))
            {
                if (auto* actor = scene.Find(npc.id))
                {
                    npc.spawnPending = true;
                    actor->SetActive(false);
                }
            }
        }
    }
    Profiler::Set(PerfCounter::StreamChunks, active.size());
    Profiler::Set(PerfCounter::StreamOverrides, changed.size());
    RespawnMonsters(player, scene);
}

bool InfiniteWorldManager::Loaded(Vec3 p) const
{
    return active.count(Coordinate(p)) != 0;
}

PlacementFailure InfiniteWorldManager::CheckFacilityPlacement(Vec3 position, bool restoring) const
{
    const auto center = Coordinate(position);
    if (OutsideVillageMap(position) && !restoring && active.find(center) == active.end())
    {
        return PlacementFailure::Unloaded;
    }
    const auto clear = [&](const WorldChunk& chunk)
    {
        const auto* economy = VillageEconomyAt(chunk.coordinate);
        if (!restoring && chunk.village.Blocks(position, 1.f, economy ? economy->funds.fundedProjects : 0))
        {
            return PlacementFailure::Facility;
        }
        if (chunk.lakeRadius > 0 && Distance(position, chunk.lakeCenter) < chunk.lakeRadius + 1.5f)
        {
            return PlacementFailure::Lake;
        }
        if (chunk.lakeShape >= 0)
        {
            for (Vec3 offset : LakeOffsets(chunk.lakeShape))
            {
                const Vec3 delta = position - (chunk.lakeCenter + offset);
                if (std::abs(delta.x) < 3.1f && std::abs(delta.z) < 3.1f)
                {
                    return PlacementFailure::Lake;
                }
            }
        }
        const bool noResources = std::none_of(chunk.resources.begin(),
                            chunk.resources.end(),
                            [&](const StreamResource& resource)
                            {
                                return (!resource.harvest.Depleted() || resource.harvest.KeepsTree()) &&
                                       Distance(position, resource.harvest.position) < 1.75f;
                            });
        return noResources ? PlacementFailure::None : PlacementFailure::Resource;
    };
    constexpr float margin = 3.5f;
    const auto first = Coordinate(position - Vec3{margin, 0, margin});
    const auto last = Coordinate(position + Vec3{margin, 0, margin});
    for (int z = first.z; z <= last.z; ++z)
    {
        for (int x = first.x; x <= last.x; ++x)
        {
            const ChunkCoordinate coordinate{x, z};
            const auto loaded = active.find(coordinate);
            const auto failure = loaded != active.end() ? clear(loaded->second)
                                 : restoring ? clear(Generate(coordinate, false)) : PlacementFailure::None;
            if (failure != PlacementFailure::None)
            {
                return failure;
            }
        }
    }
    return PlacementFailure::None;
}

bool InfiniteWorldManager::IsLakeWater(Vec3 position) const
{
    const auto it = active.find(Coordinate(position));
    if (it == active.end())
    {
        return false;
    }
    const auto& chunk = it->second;
    if (chunk.lakeShape >= 0)
    {
        for (const Vec3 offset : LakeOffsets(chunk.lakeShape))
        {
            const Vec3 delta = position - (chunk.lakeCenter + offset);
            if (std::abs(delta.x) <= TileSize * .5f && std::abs(delta.z) <= TileSize * .5f)
            {
                return true;
            }
        }
    }
    return chunk.lakeRadius > 0 && Distance(position, chunk.lakeCenter) <= chunk.lakeRadius;
}

bool InfiniteWorldManager::CanWalk(Vec3 p) const
{
    if (!Loaded(p))
        return false;
    const auto& chunk = active.at(Coordinate(p));
    const auto* economy = VillageEconomyAt(chunk.coordinate);
    if (chunk.village.Blocks(p, .4f, economy ? economy->funds.fundedProjects : 0))
    {
        return false;
    }
    if (chunk.lakeShape >= 0)
    {
        for (Vec3 offset : LakeOffsets(chunk.lakeShape))
        {
            const Vec3 delta = p - (chunk.lakeCenter + offset);
            if (std::abs(delta.x) < 2.4f && std::abs(delta.z) < 2.4f)
            {
                return false;
            }
        }
    }
    if (chunk.lakeRadius > 0 && Distance(p, chunk.lakeCenter) < chunk.lakeRadius + .4f)
    {
        return false;
    }
    for (const auto& entry : active)
        for (const auto& resource : entry.second.resources)
            if (!resource.loose && resource.harvest.BlocksMovement() && Distance(p, resource.harvest.position) < 1.05f)
                return false;
    return true;
}

bool InfiniteWorldManager::PickUpLooseSupply(Vec3 player, Inventory& inventory, SceneGraph& scene,
                                             ResourceItem& item, Vec3& location)
{
    StreamResource* closest = nullptr;
    float best = 2.5f;
    for (auto& entry : active)
    {
        for (auto& resource : entry.second.resources)
        {
            if (!resource.loose || !resource.harvest.AvailableToHarvest())
            {
                continue;
            }
            const float distance = Distance(player, resource.harvest.position);
            if (distance < best && ClearHumanPath(player, resource.harvest.position, scene))
            {
                closest = &resource;
                best = distance;
            }
        }
    }
    if (!closest)
    {
        return false;
    }
    item = closest->harvest.Item();
    location = closest->harvest.position;
    if (!inventory.Add(item, 1))
    {
        item = ResourceItem::Count;
        return true;
    }
    closest->harvest.TakeLifeForage(spawnClock, true);
    const auto record = changed.emplace(closest->id, closest->harvest);
    record.first->second = closest->harvest;
    if (auto* actor = scene.Find(closest->id))
    {
        actor->SetActive(false);
    }
    return true;
}

bool InfiniteWorldManager::CanHarvest(const StreamResource& resource,
                                      Vec3 from,
                                      Vec3 head,
                                      const SceneGraph& scene) const
{
    const Actor* actor = scene.Find(resource.id);
    if (resource.loose || !actor || !scene.IsActive(actor->Id()) || !resource.harvest.AvailableToHarvest() ||
        !resource.harvest.InNeckRange(head))
        return false;
    // Check up to the near side of the target collider; the target itself must not block its hit.
    float distance = Distance(from, resource.harvest.position);
    int steps = std::max(1, int(std::ceil(distance / .2f)));
    for (int i = 0; i < steps; ++i)
    {
        Vec3 p = from + (resource.harvest.position - from) * (float(i) / steps);
        if (Distance(p, resource.harvest.position) < .9f)
            break;
        if (scene.Blocks(p, .05f))
            return false;
    }
    return true;
}

HarvestResult InfiniteWorldManager::Harvest(const std::string& id,
                                            Vec3 from,
                                            Vec3 head,
                                            std::uint64_t strike,
                                            int damage,
                                            StatComponent& stats,
                                            Inventory& inventory,
                                            SceneGraph& scene,
                                            bool dropWood,
                                            ResourceItem* struckItem, double now)
{
    for (auto& entry : active)
        for (auto& resource : entry.second.resources)
        {
            if (resource.id != id || !CanHarvest(resource, from, head, scene))
                continue;
            auto result =
                resource.harvest.ApplyHit(HitSource::Neck,
                                          strike,
                                          head,
                                          damage,
                                          stats,
                                          inventory,
                                          RollTreeHarvestRewards(seed, id).wood,
                                          dropWood && resource.harvest.Item() == ResourceItem::Wood);
            if (result == HarvestResult::Damaged || result == HarvestResult::Collected)
            {
                if (struckItem)
                {
                    *struckItem = resource.harvest.Item();
                }
                if (result == HarvestResult::Collected)
                {
                    resource.harvest.ScheduleGrassRegrowth(now);
                    resource.harvest.ScheduleFruitRegrowth(now, static_cast<unsigned>(strike ^ seed));
                }
                changed.erase(id);
                changed.emplace(id, resource.harvest);
                if (resource.harvest.Depleted() && !resource.harvest.KeepsTree() &&
                    !resource.harvest.Nocturnal())
                {
                    scene.Find(id)->SetActive(false);
                }
            }
            return result;
        }
    return HarvestResult::Miss;
}

void InfiniteWorldManager::RefreshFruit(double now, SceneGraph& scene)
{
    const auto& time = TimeWeatherManager::Instance().State();
    if (!time.isNight)
    {
        checkedNocturnalRegrowth = false;
    }
    else if (!checkedNocturnalRegrowth || nocturnalRegrowthDay != time.dayOfYear)
    {
        // Keep offloaded sites current across calendar wrap without scanning save data every frame.
        for (auto& entry : changed)
        {
            entry.second.RefreshNocturnal();
        }
        checkedNocturnalRegrowth = true;
        nocturnalRegrowthDay = time.dayOfYear;
    }
    for (auto& chunk : active)
    {
        for (auto& resource : chunk.second.resources)
        {
            const bool grassRegrew = resource.harvest.RefreshGrass(now);
            if (grassRegrew)
            {
                if (auto* actor = scene.Find(resource.id))
                {
                    actor->SetActive(true);
                }
            }
            if (grassRegrew || resource.harvest.RefreshFruit(now) || resource.harvest.RefreshNocturnal())
            {
                const auto saved = changed.find(resource.id);
                if (saved != changed.end())
                {
                    saved->second = resource.harvest;
                }
            }
        }
    }
}

const std::map<ChunkCoordinate, WorldChunk>& InfiniteWorldManager::Chunks() const
{
    return active;
}

HumanNPC* InfiniteWorldManager::FindHuman(const std::string& id)
{
    for (auto& chunk : active)
        for (auto& npc : chunk.second.humans)
            if (npc.id == id)
                return &npc;
    return nullptr;
}

const HumanNPC* InfiniteWorldManager::FindHuman(const std::string& id) const
{
    for (const auto& chunk : active)
        for (const auto& npc : chunk.second.humans)
            if (npc.id == id)
                return &npc;
    return nullptr;
}

void InfiniteWorldManager::AwardWorldActorGrowth(HumanNPC& npc, WorldDevelopment::LifeEvent event,
                                              const MonsterGrowthObserver& onGrowth)
{
    const int fieldBonus = npc.role == HumanRole::Hunter && event != WorldDevelopment::LifeEvent::OpponentDefeated ? 4 : 0;
    const auto previousLevel = npc.growth.Level();
    const int previousHealth = npc.health;
    const int previousMax = npc.MaxHealth();
    npc.growth.Earn(event, npc.health, fieldBonus);
    if (npc.role == HumanRole::Civilian)
    {
        npc.health = WorldDevelopment::AdjustResidentHealth(previousHealth, previousMax, npc.MaxHealth());
    }
    changedHumans[npc.id] = npc;
    if (onGrowth)
    {
        onGrowth(npc, event);
        if (npc.role == HumanRole::Civilian &&
            WorldDevelopment::ResidentEquipmentUpgrade(previousLevel, npc.growth.Level()))
        {
            onGrowth(npc, WorldDevelopment::LifeEvent::ResidentEquipmentUnlocked);
        }
    }
}

bool InfiniteWorldManager::UpdateLifeForage(HumanNPC& npc, SceneGraph& scene,
                                            std::int64_t day, float seconds, int& searches,
                                            const MonsterGrowthObserver& onGrowth, StreamVillageEconomy::Worker* worker)
{
    auto& forage = npc.forage;
    if (worker && worker->item != ResourceItem::Count)
    {
        return false;
    }
    const bool resident = npc.role == HumanRole::Civilian;
    const auto canGather = [&](const StreamResource& source)
    {
        if (source.loose)
        {
            return worker && source.harvest.AvailableToHarvest();
        }
        return source.harvest.AvailableForLifeForage(resident) &&
               (!resident || WorldDevelopment::ResidentCanGather(source.harvest.Item(), npc.growth.Level(),
                                                                     worker && worker->axe, worker && worker->pickaxe));
    };
    const auto target = [&]() -> StreamResource*
    {
        const auto chunk = active.find({npc.forageChunkX, npc.forageChunkZ});
        if (forage.target < 0 || chunk == active.end() ||
            static_cast<size_t>(forage.target) >= chunk->second.resources.size())
        {
            return nullptr;
        }
        auto& source = chunk->second.resources[forage.target];
        return canGather(source) ? &source : nullptr;
    };
    auto* source = target();
    if (forage.target >= 0 && !source)
    {
        forage.Cancel();
        forage.wait = 0.f;
    }

    if (forage.collected > 1.f)
    {
        npc.goal = npc.waypoint = npc.position;
        return true;
    }
    if (!source)
    {
        if (forage.wait > 0.f || searches <= 0)
        {
            return false;
        }
        --searches;
        forage.wait = 1.f;
        const auto center = Coordinate(npc.position);
        const bool explorer = worker && WorldDevelopment::ExploresForVillage(VillageProfession(npc));
        const float homeRange = explorer ? 46.f : worker ? 18.f : 24.f;
        float best = explorer ? 34.f : 25.f;
        for (int z = center.z - 1; z <= center.z + 1; ++z)
        {
            for (int x = center.x - 1; x <= center.x + 1; ++x)
            {
                const auto chunk = active.find({x, z});
                if (chunk == active.end())
                {
                    continue;
                }
                const auto& resources = chunk->second.resources;
                for (size_t i = 0; i < resources.size(); ++i)
                {
                    const auto& resource = resources[i].harvest;
                    const Vec3 ground{resource.position.x, 0, resource.position.z};
                    const float distance = Distance(npc.position, ground);
                    const auto profession = worker ? VillageProfession(npc) : WorldDevelopment::ResidentProfession::None;
                    const bool tradeResource = worker && !resources[i].loose &&
                        ((profession == WorldDevelopment::ResidentProfession::Carpenter && worker->axe &&
                          resource.Item() == ResourceItem::Wood) ||
                         (profession == WorldDevelopment::ResidentProfession::Mason && worker->pickaxe &&
                          resource.Item() == ResourceItem::Stone));
                    const float preference = tradeResource ? -50.f : resources[i].loose ? -20.f :
                        WorldDevelopment::ProfessionPrefers(profession, resource.Item()) ? -12.f : 0.f;
                    if ((tradeResource && distance >= 34.f) || distance + preference >= best || !canGather(resources[i]) ||
                        (forage.blockedTime > 0.f && forage.blockedTarget == static_cast<int>(i) &&
                         npc.blockedForageChunkX == x && npc.blockedForageChunkZ == z))
                    {
                        continue;
                    }
                    const float angle = std::atan2(npc.position.x - ground.x, npc.position.z - ground.z);
                    for (const float turn : {0.f, 1.05f, -1.05f, 3.14159f})
                    {
                        const Vec3 direction{std::sin(angle + turn), 0, std::cos(angle + turn)};
                        const float reach = resource.Aquatic() ? 2.85f : tradeResource ? 2.5f : 1.45f;
                        const Vec3 approach = ground + direction * reach;
                        if (!OutsideVillageMap(approach) || !Loaded(approach) || Distance(npc.home, approach) > homeRange ||
                            scene.Blocks(approach))
                        {
                            continue;
                        }
                        const float score = distance + preference + (ClearHumanPath(npc.position, approach, scene) ? 0.f : 6.f);
                        if (score < best)
                        {
                            best = score;
                            forage.target = static_cast<int>(i);
                            forage.approach = approach;
                            npc.forageChunkX = x;
                            npc.forageChunkZ = z;
                        }
                        break;
                    }
                }
            }
        }
        source = target();
        if (!source)
        {
            return false;
        }
        npc.routeTimer = 0.f;
        npc.waypoint = npc.position;
        forage.wait = 30.f;
    }

    npc.goal = forage.approach;
    if (Distance(npc.position, npc.goal) > .35f)
    {
        if (forage.wait <= 0.f)
        {
            npc.blockedForageChunkX = npc.forageChunkX;
            npc.blockedForageChunkZ = npc.forageChunkZ;
            forage.SkipBlockedTarget();
            npc.goal = npc.waypoint = npc.position;
        }
        return true;
    }

    npc.goal = npc.waypoint = npc.position;
    const Vec3 direction = source->harvest.position - npc.position;
    npc.yaw = std::atan2(direction.x, direction.z);
    scene.SetWorldYaw(scene.Find(npc.id)->Id(), npc.yaw);
    const bool usingTool = worker && ((worker->pickaxe && source->harvest.Item() == ResourceItem::Stone) ||
                                     (worker->axe && source->harvest.Item() == ResourceItem::Wood));
    forage.progress += seconds * (usingTool ? 1.5f : 1.f) *
                       WorldDevelopment::ResidentGatherSpeed(npc.Profession(), source->harvest.Item());
    if (forage.progress >= (source->loose ? .45f : LifeForage::GatherSeconds) &&
        source->harvest.TakeLifeForage(spawnClock, resident))
    {
        const auto previousLevel = npc.growth.Level();
        npc.lastForageDay = day;
        forage.Finish(source->harvest.Item(), false);
        if (worker)
        {
            worker->item = source->harvest.Item();
            worker->cargo = ResidentCargo::Gathered;
        }
        AwardWorldActorGrowth(npc, WorldDevelopment::LifeEvent::ResourceCollected, onGrowth);
        forage.leveled = npc.growth.Level() > previousLevel;
        const auto record = changed.emplace(source->id, source->harvest);
        if (!record.second)
        {
            record.first->second = source->harvest;
        }
        if (source->harvest.Depleted() && !source->harvest.KeepsTree() && !source->harvest.Nocturnal())
        {
            if (auto* actor = scene.Find(source->id))
            {
                actor->SetActive(false);
            }
        }
    }
    return true;
}
WorldDevelopment::ResidentProfession HumanNPC::Profession() const
{
    if (role != HumanRole::Civilian)
    {
        return WorldDevelopment::ResidentProfession::None;
    }
    if (villageSlot == static_cast<int>(StreamVillage::MayorSlot))
    {
        return WorldDevelopment::ResidentProfession::Mayor;
    }
    if (villageSlot < 0)
    {
        return WorldDevelopment::ProfessionForResident(growth.Level(), -1);
    }
    if (recruitedRank >= 0)
    {
        return WorldDevelopment::BalancedVillageProfession(growth.Level(), recruitedRank);
    }
    const size_t slot = static_cast<size_t>(villageSlot);
    constexpr size_t memberRanks[] = {1, 2, 3, 0, 0, 4, 5};
    const size_t rank = slot < StreamVillage::ResidentCount ? memberRanks[slot] : slot - 1;
    return WorldDevelopment::BalancedVillageProfession(growth.Level(), rank);
}

WorldDevelopment::ResidentProfession InfiniteWorldManager::VillageProfession(const HumanNPC& npc)
{
    return npc.Profession();
}

void HumanNPC::CatchUpResidentGrowth(std::int64_t baseline)
{
    if (baseline <= growth.experience)
    {
        return;
    }
    const int previousHealth = health;
    const int previousMax = MaxHealth();
    growth.CatchUp(baseline, health);
    health = WorldDevelopment::AdjustResidentHealth(previousHealth, previousMax, MaxHealth());
}

size_t InfiniteWorldManager::AvailableRecruitSlot(const StreamVillageEconomy& economy) const
{
    for (size_t i = 0; i < economy.recruits.size(); ++i)
    {
        const auto saved = changedHumans.find(economy.recruits[i]);
        if (saved != changedHumans.end() && saved->second.health <= 0)
        {
            return i;
        }
    }
    return economy.recruits.size();
}

std::string InfiniteWorldManager::FindVillageRecruit(const HumanNPC& mayor, bool affordableOnly,
                                                    const std::string& busyResident) const
{
    const auto village = active.find(Coordinate(mayor.home));
    if (village == active.end() || VillageProfession(mayor) != WorldDevelopment::ResidentProfession::Mayor)
    {
        return {};
    }
    const auto* economy = VillageEconomyAt(village->first);
    if (economy && AvailableRecruitSlot(*economy) >= StreamVillage::RecruitLimit)
    {
        return {};
    }
    std::string result;
    float nearest = 96.f;
    for (const auto& entry : active)
    {
        if (entry.second.biome != village->second.biome)
        {
            continue;
        }
        for (const auto& candidate : entry.second.humans)
        {
            const float distance = Distance(candidate.position, village->second.village.center);
            if (candidate.role == HumanRole::Civilian && candidate.health > 0 && candidate.villageSlot < 0 &&
                VillageProfession(candidate) == WorldDevelopment::ResidentProfession::WanderingHunter &&
                candidate.id != busyResident && distance < nearest &&
                (!affordableOnly || (economy && economy->funds.savedGold >=
                    WorldDevelopment::HunterRecruitmentPrice(candidate.growth.Level()))))
            {
                result = candidate.id;
                nearest = distance;
            }
        }
    }
    return result;
}

bool InfiniteWorldManager::RecruitHunter(const HumanNPC& mayor, const std::string& hunterId, SceneGraph& scene)
{
    const auto village = active.find(Coordinate(mayor.home));
    if (hunterId.empty() || village == active.end() || VillageProfession(mayor) != WorldDevelopment::ResidentProfession::Mayor)
    {
        return false;
    }
    auto& economy = villageEconomies[village->first];
    const size_t rank = AvailableRecruitSlot(economy);
    if (rank >= StreamVillage::RecruitLimit)
    {
        return false;
    }
    for (auto& entry : active)
    {
        auto& people = entry.second.humans;
        const auto candidate = std::find_if(people.begin(), people.end(), [&](const auto& npc)
        {
            return npc.id == hunterId;
        });
        if (candidate == people.end())
        {
            continue;
        }
        if (entry.second.biome != village->second.biome || candidate->role != HumanRole::Civilian ||
            candidate->health <= 0 || candidate->villageSlot >= 0 ||
            VillageProfession(*candidate) != WorldDevelopment::ResidentProfession::WanderingHunter ||
            Distance(candidate->position, village->second.village.center) >= 96.f)
        {
            return false;
        }
        const int price = WorldDevelopment::HunterRecruitmentPrice(candidate->growth.Level());
        auto& destination = village->second;
        auto* actor = scene.Find(candidate->id);
        const auto* parent = scene.Find(destination.id);
        if (economy.funds.savedGold < price || !actor || !parent || destination.village.houses.empty())
        {
            return false;
        }
        HumanNPC resident = *candidate;
        WorldDevelopment::VillageJobs occupied{};
        for (const auto& member : destination.humans)
        {
            if (member.villageSlot >= 0 && member.health > 0)
            {
                occupied[static_cast<size_t>(member.Profession())]++;
            }
        }
        resident.recruitedRank = WorldDevelopment::VillageRecruitRank(resident.growth.Level(), occupied);
        resident.villageSlot = static_cast<int>(StreamVillage::ResidentCount + rank);
        resident.health = WorldDevelopment::AdjustResidentHealth(resident.health, candidate->MaxHealth(), resident.MaxHealth());
        resident.home = destination.village.houses[rank % destination.village.houses.size()] + Vec3{0, 0, 2.65f};
        resident.position = resident.goal = resident.waypoint = resident.home;
        resident.retaliateAgainst.clear();
        resident.state = HumanState::Wander;
        resident.expedition = {};
        resident.facilityRest = {};
        resident.forage = {};
        if (!scene.Reparent(actor->Id(), parent->Id()))
        {
            return false;
        }
        scene.SetWorldPosition(actor->Id(), resident.home);
        people.erase(candidate);
        destination.humans.push_back(resident);
        recruitedHunterHomes.emplace(hunterId, village->first);
        changedHumans.emplace(hunterId, resident).first->second = resident;
        if (rank == economy.recruits.size())
        {
            economy.recruits.push_back(hunterId);
            economy.workers.emplace_back();
        }
        else
        {
            const auto& previous = economy.recruits[rank];
            const auto deadResident = std::find_if(destination.humans.begin(), destination.humans.end(),
                [&](const HumanNPC& member)
                {
                    return member.id == previous;
                });
            if (deadResident != destination.humans.end())
            {
                if (const auto* deadActor = scene.Find(previous))
                {
                    scene.Destroy(deadActor->Id(), false);
                }
                destination.humans.erase(deadResident);
            }
            recruitedHunterHomes.erase(previous);
            changedHumans.at(previous).respawnAt = -1.;
            economy.recruits[rank] = hunterId;
            economy.workers[StreamVillage::ResidentCount + rank] = {};
        }
        economy.funds.savedGold -= price;
        return true;
    }
    return false;
}

InfiniteWorldManager::VillageRecruitment InfiniteWorldManager::RecruitForVillageVacancy(
    SceneGraph& scene, const std::string& busyResident)
{
    for (auto& entry : active)
    {
        auto& residents = entry.second.humans;
        int living = 0;
        HumanNPC* emergencySlot = nullptr;
        const HumanNPC* mayor = nullptr;
        for (auto& resident : residents)
        {
            if (resident.villageSlot >= 0 && resident.villageSlot < static_cast<int>(StreamVillage::ResidentCount) &&
                resident.health <= 0 && scene.Find(resident.id))
            {
                emergencySlot = &resident;
            }
            if (resident.villageSlot >= 0 && resident.health > 0)
            {
                ++living;
                if (resident.villageSlot == static_cast<int>(StreamVillage::MayorSlot))
                {
                    mayor = &resident;
                }
            }
        }
        if (!mayor || mayor->id == busyResident)
        {
            continue;
        }
        auto& economy = villageEconomies[entry.first];
        const bool emergencyDue = economy.EmergencyRecruitDue(
            living, spawnClock, TimeWeatherManager::Instance().Settings().secondsPerDay);
        if (living >= static_cast<int>(StreamVillage::ResidentCount))
        {
            continue;
        }
        const auto candidate = FindVillageRecruit(*mayor, true, busyResident);
        if (!candidate.empty() && RecruitHunter(*mayor, candidate, scene))
        {
            if (living + 1 > 2)
            {
                economy.lowPopulationSince = -1.;
            }
            return VillageRecruitment::Hunter;
        }
        if (emergencyDue && emergencySlot)
        {
            const auto canExit = [&](Vec3 point)
            {
                return OutsideVillageMap(point) && Loaded(point) && !scene.Blocks(point);
            };
            const Vec3 exit = CollisionEscape(emergencySlot->home, canExit);
            if (!canExit(exit))
            {
                continue;
            }
            HumanNPC successor;
            successor.id = emergencySlot->id;
            successor.role = HumanRole::Civilian;
            successor.villageSlot = emergencySlot->villageSlot;
            successor.spawnGeneration = emergencySlot->spawnGeneration + 1;
            successor.home = emergencySlot->home;
            successor.position = successor.goal = successor.waypoint = exit;
            successor.random = emergencySlot->random + successor.spawnGeneration;
            successor.health = successor.MaxHealth();
            *emergencySlot = successor;
            economy.workers[successor.villageSlot] = {};
            economy.lowPopulationSince = living < 2 ? spawnClock : -1.;
            changedHumans[successor.id] = successor;
            auto* actor = scene.Find(successor.id);
            scene.SetWorldPosition(actor->Id(), successor.position);
            actor->SetActive(true);
            return VillageRecruitment::Emergency;
        }
    }
    return VillageRecruitment::None;
}

bool InfiniteWorldManager::UpdateVillageExpedition(const WorldChunk& chunk, HumanNPC& npc, const SceneGraph& scene,
                                                   std::int64_t day, float dt)
{
    if (!WorldDevelopment::ExploresForVillage(VillageProfession(npc)))
    {
        npc.expedition.phase = ResidentExpedition::Phase::None;
        return false;
    }
    using Phase = ResidentExpedition::Phase;
    auto& trip = npc.expedition;
    if (trip.phase == Phase::None)
    {
        if (trip.lastDay == day || npc.forage.target >= 0)
        {
            return false;
        }
        const float heading = ((npc.random + static_cast<unsigned>(day) * 97) % 360) * .01745329252f;
        const Vec3 desired = chunk.village.center + Vec3{std::cos(heading), 0, std::sin(heading)} * 40.f;
        float best = std::numeric_limits<float>::max();
        Vec3 destination{};
        for (int z = chunk.coordinate.z - 2; z <= chunk.coordinate.z + 2; ++z)
        {
            for (int x = chunk.coordinate.x - 2; x <= chunk.coordinate.x + 2; ++x)
            {
                const auto nearby = active.find({x, z});
                if (nearby == active.end())
                {
                    continue;
                }
                for (const Vec3 point : nearby->second.tiles)
                {
                    const float radius = Distance(point, chunk.village.center);
                    const float score = Distance(point, desired);
                    if (radius >= 28.f && radius <= 46.f && Distance(npc.home, point) <= 49.f &&
                        score < best && !scene.Blocks(point))
                    {
                        best = score;
                        destination = point;
                    }
                }
            }
        }
        trip.lastDay = day;
        if (best == std::numeric_limits<float>::max())
        {
            return false;
        }
        trip.phase = Phase::Scout;
        trip.destination = destination;
        trip.remaining = 40.f;
        npc.routeTimer = 0.f;
        npc.forage.Cancel();
    }
    trip.remaining -= dt;
    if (trip.phase == Phase::Scout &&
        (trip.remaining <= 0.f || Distance(npc.position, trip.destination) < .25f))
    {
        trip.phase = Phase::Return;
        trip.destination = npc.home;
        trip.remaining = 42.f;
        npc.routeTimer = 0.f;
    }
    if (trip.phase == Phase::Return &&
        (trip.remaining <= 0.f || Distance(npc.position, trip.destination) < .5f))
    {
        trip.phase = Phase::None;
        return false;
    }
    npc.goal = trip.destination;
    npc.speed = 2.1f;
    return true;
}

bool InfiniteWorldManager::UpdateVillageGarden(WorldChunk& chunk, HumanNPC& npc, const SceneGraph& scene,
                                               float dt, const MonsterGrowthObserver& onGrowth)
{
    using Phase = VillageGardenDuty::Phase;
    using Kind = StreamVillage::Facility;
    auto& village = villageEconomies[chunk.coordinate];
    auto& duty = npc.gardenDuty;
    if (village.funds.fundedProjects < WorldDevelopment::VillageGardenStage ||
        spawnClock < village.gardenReadyAt || TimeWeatherManager::Instance().State().LakeFrozen())
    {
        duty.Reset();
        return false;
    }
    duty.retry = std::max(0.f, duty.retry - dt);
    if (duty.retry > 0.f)
    {
        return false;
    }
    const auto facility = [&](Kind kind)
    {
        return std::find_if(chunk.village.props.begin(), chunk.village.props.end(), [&](const auto& prop)
        {
            return prop.kind == kind;
        });
    };
    const auto bucket = facility(Kind::Bucket);
    const auto garden = facility(Kind::Garden);
    if (bucket == chunk.village.props.end() || garden == chunk.village.props.end() ||
        !village.ClaimGarden(npc.id, spawnClock))
    {
        duty.Reset();
        return false;
    }
    const auto canStand = [&](Vec3 point)
    {
        return OutsideVillageMap(point) && Loaded(point) && !scene.Blocks(point) && !IsLakeWater(point);
    };
    const Vec3 destinations[] = {bucket->position, duty.shore, garden->position, chunk.village.center};
    Vec3 target = destinations[static_cast<size_t>(duty.phase)];
    target.y = 0.f;
    const float reach = duty.phase == Phase::Pond ? .22f : 2.65f;
    if (Distance(npc.position, target) > reach)
    {
        if (duty.phase != Phase::Pond)
        {
            float best = std::numeric_limits<float>::max();
            Vec3 approach{};
            for (int side = 0; side < 8; ++side)
            {
                const float angle = side * .78539816f;
                const Vec3 candidate = target + Vec3{2.45f * std::cos(angle), 0, 2.45f * std::sin(angle)};
                const float score = Distance(npc.position, candidate);
                if (score < best && canStand(candidate))
                {
                    approach = candidate;
                    best = score;
                }
            }
            if (best == std::numeric_limits<float>::max())
            {
                duty.Reset(12.f);
                return false;
            }
            target = approach;
        }
        if (!canStand(target))
        {
            duty.Reset(12.f);
            return false;
        }
        if (Distance(npc.goal, target) > .35f)
        {
            npc.routeTimer = 0.f;
        }
        npc.goal = target;
        npc.speed = 1.85f;
        npc.forage.Cancel();
        duty.active = true;
        return true;
    }

    duty.active = true;
    npc.forage.Cancel();
    npc.goal = npc.waypoint = npc.position;
    switch (duty.phase)
    {
    case Phase::Bucket:
    {
        float best = std::numeric_limits<float>::max();
        const auto tryShore = [&](Vec3 water, float radius, int sides)
        {
            for (int side = 0; side < sides; ++side)
            {
                const float angle = side * 6.2831853f / sides;
                const Vec3 candidate = water + Vec3{radius * std::cos(angle), -water.y, radius * std::sin(angle)};
                if (!canStand(candidate) || Distance(candidate, npc.home) > VillageGardenDuty::SearchRadius)
                {
                    continue;
                }
                const float score = Distance(npc.position, candidate) +
                                    (ClearHumanPath(npc.position, candidate, scene) ? 0.f : 30.f);
                if (score < best)
                {
                    best = score;
                    duty.shore = candidate;
                }
            }
        };
        for (const auto& entry : active)
        {
            const auto& lake = entry.second;
            if (lake.lakeRadius <= 0 || Distance(lake.lakeCenter, npc.home) > VillageGardenDuty::SearchRadius + 10.f)
            {
                continue;
            }
            if (lake.lakeShape >= 0)
            {
                for (const Vec3 offset : LakeOffsets(lake.lakeShape))
                {
                    tryShore(lake.lakeCenter + offset, TileSize * .5f + .55f, 4);
                }
            }
            tryShore(lake.lakeCenter, lake.lakeRadius + .75f, 16);
        }
        if (best == std::numeric_limits<float>::max())
        {
            duty.Reset(12.f);
            return false;
        }
        village.gardenBucketAway = true;
        duty.phase = Phase::Pond;
        break;
    }
    case Phase::Pond:
        duty.phase = Phase::Water;
        break;
    case Phase::Water:
        npc.yaw = std::atan2(target.x - npc.position.x, target.z - npc.position.z);
        duty.watering += dt;
        if (duty.watering >= VillageGardenDuty::WateringSeconds)
        {
            village.gardenBucketAway = false;
            duty.phase = Phase::Chest;
        }
        break;
    case Phase::Chest:
        if (village.StoreGardenHarvest(spawnClock))
        {
            AwardWorldActorGrowth(npc, WorldDevelopment::LifeEvent::WorkCompleted, onGrowth);
        }
        duty.Reset(12.f);
        break;
    }
    return true;
}

bool InfiniteWorldManager::UpdateVillageRest(WorldChunk& chunk, HumanNPC& npc, SceneGraph& scene, float dt)
{
    auto& rest = npc.facilityRest;
    const auto* economy = VillageEconomyAt(chunk.coordinate);
    if (!economy)
    {
        return false;
    }
    const int maximum = npc.MaxHealth();
    const bool needsRecovery = ResidentNeedsRecovery(npc.health, maximum);
    if (needsRecovery && rest.prop >= 0 && rest.activity != ResidentFacilityActivity::Seat)
    {
        rest.End();
        rest.cooldown = 0.f;
    }
    if (rest.prop < 0)
    {
        rest.cooldown = std::max(0.f, rest.cooldown - dt);
        if (rest.cooldown > 0.f || (!needsRecovery &&
            (npc.forage.target >= 0 || economy->workers[npc.villageSlot].item != ResourceItem::Count)))
        {
            return false;
        }
        using Kind = StreamVillage::Facility;
        constexpr Kind choices[] = {Kind::Chair, Kind::Fire, Kind::Garden};
        for (size_t option = 0; option < (needsRecovery ? 1 : std::size(choices)); ++option)
        {
            const auto preference = needsRecovery ? 0 : (rest.visits + option) % std::size(choices);
            for (size_t i = 0; i < chunk.village.props.size(); ++i)
            {
                const auto& prop = chunk.village.props[i];
                if (prop.kind != choices[preference] || !prop.Active(economy->funds.fundedProjects) ||
                    Distance(npc.position, prop.position) > 20.f ||
                    std::any_of(chunk.humans.begin(), chunk.humans.end(), [&](const auto& other)
                    {
                        return other.facilityRest.prop == static_cast<int>(i);
                    }))
                {
                    continue;
                }
                const float clearance = std::max(TileSize * .55f,
                                                 std::max(prop.collider.halfX, prop.collider.halfZ) + .75f);
                const Vec3 approach = prop.position + Vec3{clearance * std::sin(prop.yaw), -prop.position.y,
                                                           clearance * std::cos(prop.yaw)};
                if (!Loaded(approach) || scene.Blocks(approach))
                {
                    continue;
                }
                npc.forage.Cancel();
                rest.prop = static_cast<int>(i);
                rest.activity = static_cast<ResidentFacilityActivity>(preference);
                rest.seat = prop.position;
                rest.approach = approach;
                rest.yaw = prop.yaw;
                ++rest.visits;
                npc.routeTimer = 0.f;
                break;
            }
            if (rest.prop >= 0)
            {
                break;
            }
        }
        if (rest.prop < 0)
        {
            rest.End();
            return false;
        }
    }
    if (!chunk.village.props[rest.prop].Active(economy->funds.fundedProjects))
    {
        rest.End();
        return false;
    }
    if (Distance(npc.position, rest.approach) > .17f)
    {
        rest.approachTime += dt;
        if (rest.approachTime >= 15.f)
        {
            rest.End();
            return false;
        }
        npc.goal = rest.approach;
        npc.speed = 1.65f;
        return true;
    }
    npc.goal = npc.waypoint = npc.position;
    npc.yaw = rest.activity == ResidentFacilityActivity::Seat ? rest.yaw : rest.yaw + 3.14159265f;
    if (auto* actor = scene.Find(npc.id))
    {
        scene.SetWorldYaw(actor->Id(), npc.yaw);
    }
    const bool resting = rest.Advance(dt);
    if (!resting && rest.activity == ResidentFacilityActivity::Seat)
    {
        npc.health = std::min(maximum, npc.health + ResidentChairRecovery(maximum));
        changedHumans[npc.id] = npc;
        return true;
    }
    return resting;
}

bool InfiniteWorldManager::UpdateVillageWork(WorldChunk& chunk, HumanNPC& npc, SceneGraph& scene,
                                             std::int64_t day, const MonsterGrowthObserver& onGrowth, bool recoveryOnly)
{
    auto& economy = villageEconomies[chunk.coordinate];
    auto& worker = economy.workers[npc.villageSlot];
    using Kind = StreamVillage::Facility;
    using Profession = WorldDevelopment::ResidentProfession;
    using Item = ResourceItem;
    const auto station = [&](Kind kind) -> const StreamVillage::Prop*
    {
        for (const auto& prop : chunk.village.props)
        {
            if (prop.kind == kind && prop.Active(economy.funds.fundedProjects))
            {
                return &prop;
            }
        }
        return nullptr;
    };
    const auto* shelf = station(Kind::Shelf);
    const auto* fire = station(Kind::Fire);
    const auto* rack = station(Kind::Rack);
    const auto profession = VillageProfession(npc);
    const bool cook = profession == Profession::Cook;
    const bool smith = profession == Profession::Blacksmith;
    const auto slot = [](Item item) { return static_cast<size_t>(item); };
    const auto canDry = [&](Item item) { return rack && economy.drying == Item::Count && item != Item::Coconut; };
    const auto canRoast = [&](Item item) { return fire && (item == Item::Banana || item == Item::Coconut); };
    enum class Task { Deposit, TakeFood, Dry, Roast, Recover, Display, Eat, TakeRecipe, Forge, Equip, Woodwork };
    Task task = Task::Deposit;
    Vec3 destination = chunk.village.center;
    Item item = worker.item;
    const VillageForgeRecipe* recipe = nullptr;

    bool eatFromStock = false;
    if (recoveryOnly)
    {
        item = Item::Count;
        for (const auto food : VillageMeals)
        {
            if (shelf && economy.CanTake(food, spawnClock))
            {
                item = food;
                destination = shelf->position;
                break;
            }
        }
        if (item == Item::Count)
        {
            for (const auto food : VillageMeals)
            {
                if (economy.stock[slot(food)] > 0)
                {
                    item = food;
                    eatFromStock = true;
                    break;
                }
            }
        }
        task = Task::Eat;
    }
    else if (item != Item::Count)
    {
        switch (worker.cargo)
        {
        case ResidentCargo::Gathered:
            break;
        case ResidentCargo::Ingredient:
            if (shelf && canDry(item))
            {
                task = Task::Dry;
                destination = rack->position;
            }
            else if (shelf && canRoast(item))
            {
                task = Task::Roast;
                destination = fire->position;
            }
            break;
        case ResidentCargo::Prepared:
            if (shelf)
            {
                task = Task::Display;
                destination = shelf->position;
            }
            break;
        case ResidentCargo::ForgeMaterials:
        case ResidentCargo::WorkshopWood:
            if (shelf)
            {
                task = worker.cargo == ResidentCargo::ForgeMaterials ? Task::Forge : Task::Woodwork;
                destination = shelf->position + Vec3{0, 0, 2.f};
            }
            break;
        }
    }
    else if (shelf)
    {
        if (item == Item::Count)
        {
            const bool guard = profession == Profession::PatrolGuard;
            const Item needs[] = {
                profession == Profession::Carpenter && !worker.axe ? Item::Axe : Item::Count,
                profession == Profession::Mason && !worker.pickaxe ? Item::Pickaxe : Item::Count,
                (guard || (!cook && !smith && npc.growth.Level() >= WorldDevelopment::ResidentWeaponLevel)) &&
                    !worker.weapon ?
                    Item::Staff : Item::Count,
                !worker.armor ? Item::ShellVest : Item::Count,
                profession == Profession::Carpenter ? Item::Wood : Item::Count
            };
            for (auto need : needs)
            {
                if (need != Item::Count && economy.CanTake(need, spawnClock))
                {
                    task = Task::Equip;
                    item = need;
                    destination = shelf->position;
                    break;
                }
            }
        }
        if (item == Item::Count && smith)
        {
            int carpentersWithoutAxe = 0;
            int masonsWithoutPickaxe = 0;
            for (const auto& member : chunk.humans)
            {
                if (member.role != HumanRole::Civilian || member.health <= 0 || member.villageSlot < 0)
                {
                    continue;
                }
                const auto& equipment = economy.workers[member.villageSlot];
                const auto job = VillageProfession(member);
                carpentersWithoutAxe += job == Profession::Carpenter && !equipment.axe;
                masonsWithoutPickaxe += job == Profession::Mason && !equipment.pickaxe;
            }
            recipe = NextVillageForgeRecipe(economy, carpentersWithoutAxe, masonsWithoutPickaxe);
            if (recipe)
            {
                item = recipe->output;
                task = Task::TakeRecipe;
            }
        }
        if (item == Item::Count && cook)
        {
            if (rack && economy.drying != Item::Count && spawnClock >= economy.dryingReadyAt)
            {
                item = economy.drying;
                task = Task::Recover;
                destination = rack->position;
            }
            else
            {
                for (auto input : {Item::Banana, Item::Coconut, Item::Mushroom, Item::Seaweed})
                {
                    if (economy.stock[slot(input)] > 0 && (canDry(input) || canRoast(input)))
                    {
                        item = input;
                        task = Task::TakeFood;
                        break;
                    }
                }
            }
        }
        if (item == Item::Count &&
            (npc.health < npc.MaxHealth() || worker.lastMeal != day))
        {
            for (const auto food : VillageMeals)
            {
                if (economy.CanTake(food, spawnClock))
                {
                    task = Task::Eat;
                    item = food;
                    destination = shelf->position;
                    break;
                }
            }
        }
    }
    if (item == Item::Count)
    {
        return false;
    }

    npc.forage.Cancel();
    npc.speed = 1.85f;
    if (Distance(npc.position, destination) > 2.9f)
    {
        if (npc.hasVillageWorkApproach && Distance(destination, npc.villageWorkStation) < .1f &&
            Loaded(npc.villageWorkApproach) && !scene.Blocks(npc.villageWorkApproach))
        {
            npc.goal = npc.villageWorkApproach;
            return true;
        }

        float nearest = std::numeric_limits<float>::max();
        Vec3 target = npc.position;
        for (int direction = 0; direction < 8; ++direction)
        {
            const float angle = direction * .78539816f;
            const Vec3 approach = destination + Vec3{2.6f * std::cos(angle), 0, 2.6f * std::sin(angle)};
            if (!Loaded(approach) || !OutsideVillageMap(approach) || scene.Blocks(approach))
            {
                continue;
            }
            const float score = Distance(npc.position, approach) +
                                (ClearHumanPath(npc.position, approach, scene) ? 0.f : 20.f);
            if (score < nearest)
            {
                nearest = score;
                target = approach;
            }
        }
        if (nearest == std::numeric_limits<float>::max())
        {
            npc.villageWorkRetry = 5.f;
            return false;
        }
        if (Distance(npc.goal, target) > .1f)
        {
            npc.routeTimer = 0.f;
        }
        npc.goal = target;
        npc.villageWorkStation = destination;
        npc.villageWorkApproach = target;
        npc.hasVillageWorkApproach = true;
        return true;
    }
    npc.hasVillageWorkApproach = false;
    npc.goal = npc.waypoint = npc.position;

    const bool producing = task == Task::Forge || task == Task::Roast || task == Task::Dry;
    if (producing)
    {
        const Vec3 facing = destination - npc.position;
        npc.yaw = std::atan2(facing.x, facing.z);
        if (const auto* actor = scene.Find(npc.id))
        {
            scene.SetWorldYaw(actor->Id(), npc.yaw);
        }
        if (!worker.production.Ready(item, spawnClock, WorldDevelopment::ProfessionStats(profession).production))
        {
            return true;
        }
    }
    const size_t index = slot(item);
    switch (task)
    {
    case Task::Deposit:
        if (economy.stock[index] >= VillageEconomy::SupplyLimit)
        {
            return false;
        }
        ++economy.stock[index];
        if (worker.cargo == ResidentCargo::Gathered && economy.DepositIncome(WorldDevelopment::SalePrice(item)))
        {
            SyncVillageFacilities(chunk, scene);
        }
        worker.item = Item::Count;
        break;
    case Task::TakeFood:
        --economy.stock[index];
        worker.item = item;
        worker.cargo = ResidentCargo::Ingredient;
        break;
    case Task::Dry:
        economy.drying = item;
        economy.dryingReadyAt = spawnClock + TimeWeatherManager::Instance().Settings().secondsPerDay * .5;
        worker.item = Item::Count;
        break;
    case Task::Roast:
        worker.item = item == Item::Banana ? Item::RoastedBanana : Item::RoastedCoconut;
        worker.cargo = ResidentCargo::Prepared;
        break;
    case Task::Recover:
        economy.drying = Item::Count;
        economy.dryingReadyAt = 0.;
        worker.item = item;
        worker.cargo = ResidentCargo::Prepared;
        break;
    case Task::Display:
        if (!economy.PutOnDisplay(item, spawnClock))
        {
            return false;
        }
        worker.item = Item::Count;
        break;
    case Task::Eat:
        --(eatFromStock ? economy.stock : economy.display)[index];
        worker.lastMeal = day;
        npc.health += std::min(npc.MaxHealth() - npc.health, std::max(5, ItemNutrition(item).health));
        changedHumans[npc.id] = npc;
        break;
    case Task::TakeRecipe:
        for (const auto input : recipe->materials)
        {
            if (input.count > 0)
            {
                economy.stock[slot(input.item)] -= input.count;
            }
        }
        worker.item = item;
        worker.cargo = item == Item::Wood ? ResidentCargo::Prepared : ResidentCargo::ForgeMaterials;
        break;
    case Task::Forge:
        worker.cargo = ResidentCargo::Prepared;
        break;
    case Task::Equip:
        --economy.display[index];
        worker.axe |= item == Item::Axe;
        worker.pickaxe |= item == Item::Pickaxe;
        worker.weapon |= item == Item::Staff;
        worker.armor |= item == Item::ShellVest;
        if (item == Item::Wood)
        {
            worker.item = item;
            worker.cargo = ResidentCargo::WorkshopWood;
        }
        break;
    case Task::Woodwork:
        worker.item = Item::Count;
        AwardWorldActorGrowth(npc, WorldDevelopment::LifeEvent::WorkCompleted, onGrowth);
        break;
    }
    const bool completedWork = task == Task::Forge || task == Task::Woodwork || task == Task::Dry ||
                               task == Task::Roast;
    if (completedWork && worker.lastWork != day)
    {
        worker.lastWork = day;
        if (economy.DepositIncome(12))
        {
            SyncVillageFacilities(chunk, scene);
        }
    }
    return true;
}

void InfiniteWorldManager::AdvanceBossEntrances(float dt)
{
    for (auto& effect : bossEntrances)
    {
        effect.remaining = std::max(0.f, effect.remaining - dt);
    }
}

bool InfiniteWorldManager::ConsumeBossAppearance()
{
    const bool appeared = bossAppearancePending;
    bossAppearancePending = false;
    return appeared;
}

#ifndef NDEBUG
void InfiniteWorldManager::RaiseDebugActorLevels(int minimumLevel)
{
    const auto raise = [minimumLevel](HumanNPC& actor)
    {
        const int previousMax = actor.MaxHealth();
        actor.growth.EnsureLevel(minimumLevel);
        if (actor.health > 0)
        {
            actor.health += actor.MaxHealth() - previousMax;
        }
    };
    for (auto& chunk : active)
    {
        for (auto& actor : chunk.second.humans)
        {
            raise(actor);
        }
    }
    for (auto& entry : changedHumans)
    {
        raise(entry.second);
    }
}

const WorldChunk* InfiniteWorldManager::DebugBossChunk() const
{
    const auto found = active.find({-1000000, -1000000});
    return found == active.end() ? nullptr : &found->second;
}

const char* InfiniteWorldManager::SpawnDebugBoss(Vec3 position, SceneGraph& scene)
{
    const auto* root = scene.Find("actors");
    if (!root)
    {
        return nullptr;
    }
    auto& arena = active[{-1000000, -1000000}];
    const auto season = TimeWeatherManager::Instance().State().season;
    const auto species = arena.humans.empty()
        ? (season == Season::Summer ? MonsterSpecies::Scorpion : MonsterSpecies::Bee)
        : (arena.humans.front().species == MonsterSpecies::Bee ? MonsterSpecies::Scorpion : MonsterSpecies::Bee);
    arena.id = "debug-boss-arena";
    if (const auto* old = scene.Find(arena.id))
    {
        scene.Destroy(old->Id(), false);
    }
    arena.humans.clear();
    debugBossRecord = {};
    auto& parent = scene.Ensure(arena.id, root->Id());
    HumanNPC boss;
    boss.id = arena.id + "/boss";
    boss.role = HumanRole::Hunter;
    boss.species = species;
    boss.seasonalBoss = boss.debugBoss = true;
    boss.home = boss.position = boss.goal = boss.waypoint = position;
    boss.health = boss.MaxHealth();
    scene.Ensure(boss.id, parent.Id(), position);
    arena.humans.push_back(std::move(boss));
    bossEntrances[2] = {position, BossEntrance::Duration, species == MonsterSpecies::Bee ? 0u : 1u};
    bossAppearancePending = true;
    return arena.humans.front().DisplayName();
}
#endif

std::array<InfiniteWorldManager::BossArrivalProgress, 2> InfiniteWorldManager::BossArrivals() const
{
    const double secondsPerDay = TimeWeatherManager::Instance().Settings().secondsPerDay;
    std::array<BossArrivalProgress, 2> result{};
    for (size_t i = 0; i < result.size(); ++i)
    {
        const auto& record = seasonalBosses[i];
        const double due = record.nextAppearance > 0. ? record.nextAppearance : BossArrivalDays * secondsPerDay;
        result[i] = {record.kills, std::max(0., due - spawnClock) * 24. / secondsPerDay, record.health > 0};
    }
    return result;
}

void InfiniteWorldManager::UpdateSeasonalBosses(Vec3 player, SceneGraph& scene)
{
    const double interval = BossArrivalDays * TimeWeatherManager::Instance().Settings().secondsPerDay;
    if (!OutsideVillageMap(player))
        return;
    for (auto& entry : active)
    {
        auto& humans = entry.second.humans;
        humans.erase(std::remove_if(humans.begin(), humans.end(), [&](const HumanNPC& npc) {
            if (!npc.bossMinion || npc.debugBoss ||
                seasonalBosses[npc.species == MonsterSpecies::Bee ? 0 : 1].health > 0)
                return false;
            if (const auto* actor = scene.Find(npc.id))
                scene.Destroy(actor->Id(), false);
            return true;
        }), humans.end());
    }
    for (unsigned season = 0; season < seasonalBosses.size(); ++season)
    {
        auto& record = seasonalBosses[season];
        const auto species = season == 0 ? MonsterSpecies::Bee : MonsterSpecies::Scorpion;
        const bool present = std::any_of(active.begin(), active.end(), [&](const auto& entry) {
            return std::any_of(entry.second.humans.begin(), entry.second.humans.end(), [&](const HumanNPC& npc) {
                return npc.seasonalBoss && !npc.debugBoss && npc.species == species && npc.health > 0;
            });
        });
        const bool sameEncounter = record.health > 0;
        const double due = record.nextAppearance > 0. ? record.nextAppearance : interval;
        if (present || (!sameEncounter && record.kills < BossArrivalKills && spawnClock < due))
            continue;
        const double cycle = sameEncounter ? record.cycle : record.cycle + 1.;
        const unsigned day = 0;
        const std::string id = "seasonal-boss/" + std::to_string(season) + "/0/" +
                               std::to_string(static_cast<unsigned long long>(cycle));
        const Biome habitat = season == 0 ? Biome::Grassland : Biome::Desert;
        WorldChunk* site = nullptr;
        Vec3 position;
        float bestScore = 50.f;
        for (auto& entry : active)
        {
            auto& chunk = entry.second;
            if (chunk.biome != habitat)
            {
                continue;
            }
            bool preferredSite = chunk.lakeRadius > 0.f || chunk.lakeShape >= 0;
            if (season == 0)
            {
                const auto coordinate = chunk.coordinate;
                preferredSite = BiomeForChunk(seed, {coordinate.x - 1, coordinate.z}) == Biome::Forest ||
                                BiomeForChunk(seed, {coordinate.x + 1, coordinate.z}) == Biome::Forest ||
                                BiomeForChunk(seed, {coordinate.x, coordinate.z - 1}) == Biome::Forest ||
                                BiomeForChunk(seed, {coordinate.x, coordinate.z + 1}) == Biome::Forest;
            }
            for (const auto& monster : chunk.humans)
            {
                if (monster.role != HumanRole::Hunter || monster.bossMinion)
                {
                    continue;
                }
                for (const Vec3 offset : {Vec3{4, 0, 0}, Vec3{-4, 0, 0}, Vec3{0, 0, 4}, Vec3{0, 0, -4}})
                {
                    const Vec3 point = monster.home + offset;
                    const float distance = Distance(point, player);
                    const float score = distance + (preferredSite ? 0.f : 8.f);
                    const auto coordinate = Coordinate(point);
                    if (distance >= 16.f && distance < 42.f && score < bestScore &&
                        coordinate.x == chunk.coordinate.x && coordinate.z == chunk.coordinate.z &&
                        OutsideVillageMap(point) && !scene.Blocks(point, 1.2f))
                    {
                        bestScore = score;
                        site = &chunk;
                        position = point;
                    }
                }
            }
        }
        if (!site)
        {
            continue;
        }

        HumanNPC boss;
        boss.id = id;
        boss.role = HumanRole::Hunter;
        boss.species = season == 0 ? MonsterSpecies::Bee : MonsterSpecies::Scorpion;
        boss.seasonalBoss = true;
        boss.home = boss.position = boss.goal = boss.waypoint = position;
        boss.health = sameEncounter ? record.health : boss.MaxHealth();
        if (!sameEncounter)
        {
            record = {cycle, day, boss.health, false, false, 0, spawnClock + interval};
        }
        auto& actor = scene.Ensure(boss.id, scene.Find(site->id)->Id());
        scene.SetWorldPosition(actor.Id(), position);
        site->humans.push_back(std::move(boss));
        if (!sameEncounter)
        {
            bossEntrances[season] = {position, BossEntrance::Duration, season};
            bossAppearancePending = true;
        }
    }
}

void InfiniteWorldManager::RecordSeasonalBossHealth(const HumanNPC& boss)
{
    if (!boss.debugBoss)
    {
        auto& record = seasonalBosses[boss.species == MonsterSpecies::Bee ? 0 : 1];
        if (record.health > 0 && boss.health == 0)
            record.nextAppearance = spawnClock + BossArrivalDays * TimeWeatherManager::Instance().Settings().secondsPerDay;
        record.health = boss.health;
    }
}

void InfiniteWorldManager::SpawnBossMinions(WorldChunk& chunk, HumanNPC& boss, SceneGraph& scene, unsigned count)
{
    const auto origin = boss.position;
    const auto species = boss.species;
    const bool debug = boss.debugBoss;
    const auto prefix = boss.id + "/minion/" + std::to_string(count) + "/";
    const auto parent = scene.Find(chunk.id)->Id();
    unsigned spawned = 0;
    for (unsigned i = 0; i < 40 && spawned < count; ++i)
    {
        const float angle = 2.399963f * i;
        const float radius = 2.5f + .12f * i;
        const Vec3 point = origin + Vec3{std::sin(angle) * radius, 0, std::cos(angle) * radius};
        if ((!debug && (!OutsideVillageMap(point) || !Loaded(point))) || scene.Blocks(point, .45f))
        {
            continue;
        }
        HumanNPC minion;
        minion.id = prefix + std::to_string(spawned++);
        minion.role = HumanRole::Hunter;
        minion.species = species;
        minion.bossMinion = true;
        minion.debugBoss = debug;
        minion.health = minion.MaxHealth();
        minion.random = seed ^ (i + 1);
        minion.position = minion.home = minion.goal = minion.waypoint = point;
        auto& actor = scene.Ensure(minion.id, parent);
        scene.SetWorldPosition(actor.Id(), point);
        chunk.humans.push_back(std::move(minion));
    }
}

bool InfiniteWorldManager::UpdateSeasonalBoss(HumanNPC& boss, float seconds, Vec3 player, bool playerInDanger,
                                             SceneGraph& scene, int& damage, bool* playerPoisoned)
{
    using Move = HumanNPC::BossMove;
    const bool bee = boss.species == MonsterSpecies::Bee;
    const bool enraged = boss.Enraged();
    const int attack = MonsterDamageForTime((bee ? 14 : 18) + (enraged ? 7 : 0),
                                            TimeWeatherManager::Instance().State().isNight);
    const auto canHit = [&](Vec3 from, Vec3 to)
    {
        return playerInDanger && ClearHumanPath(from, to, scene);
    };
    if (boss.poisonPoolTime > 0.f)
    {
        boss.poisonPoolTime = std::max(0.f, boss.poisonPoolTime - seconds);
        if (playerPoisoned && playerInDanger && Distance(player, boss.poisonPool) <= 1.35f)
        {
            *playerPoisoned = true;
        }
    }
    if (boss.poisonFlight > 0.f)
    {
        boss.poisonFlight = std::max(0.f, boss.poisonFlight - seconds);
        if (boss.poisonFlight == 0.f)
        {
            boss.poisonPool = boss.bossAim;
            boss.poisonPoolTime = 6.f;
        }
        return true;
    }
    if (boss.shotTime > 0.f)
    {
        const float previous = (1.f - boss.shotTime) * 11.f;
        boss.shotTime = std::max(0.f, boss.shotTime - seconds);
        const float travelled = (1.f - boss.shotTime) * 11.f;
        for (const float offset : {-0.30f, 0.f, 0.30f})
        {
            const Vec3 direction{std::sin(boss.yaw + offset), 0, std::cos(boss.yaw + offset)};
            const Vec3 delta = player - boss.shotOrigin;
            const float along = delta.x * direction.x + delta.z * direction.z;
            if (!boss.shotHit && along >= previous - .35f && along <= travelled + .35f &&
                Distance(delta, direction * along) <= .42f && canHit(boss.shotOrigin, player))
            {
                damage += attack;
                boss.shotHit = true;
            }
        }
        return true;
    }
    if (boss.dashRemaining > 0.f)
    {
        const Vec3 forward{std::sin(boss.yaw), 0, std::cos(boss.yaw)};
        const float step = std::min(boss.dashRemaining, seconds * (enraged ? 21.f : 15.f));
        const Vec3 next = boss.position + forward * step;
        const Vec3 offset = player - boss.position;
        const float along = offset.x * forward.x + offset.z * forward.z;
        if (!boss.shotHit && canHit(boss.position, player) && along >= -.35f && along <= step + .85f &&
            Distance(offset, forward * along) <= .8f)
        {
            damage += attack;
            boss.shotHit = true;
        }
        if ((!boss.debugBoss && (!OutsideVillageMap(next) || !Loaded(next))) || !ClearHumanPath(boss.position, next, scene) ||
            scene.Blocks(next, .65f))
        {
            boss.dashRemaining = 0.f;
            return true;
        }
        boss.dashRemaining -= step;
        boss.position = boss.waypoint = next;
        boss.moving = true;
        scene.SetWorldPosition(scene.Find(boss.id)->Id(), next);
        return true;
    }

    boss.bossRecovery = std::max(0.f, boss.bossRecovery - seconds);
    if (boss.bossMove == Move::Ready)
    {
        auto& record = boss.debugBoss ? debugBossRecord : seasonalBosses[bee ? 0 : 1];
        const bool summonEnragedWave = enraged && !record.enragedWave && playerInDanger;
        const float range = enraged && !bee ? 4.5f : bee ? 5.5f : 4.f;
        const float distance = Distance(boss.position, player);
        if (boss.bossRecovery > 0.f && !summonEnragedWave)
        {
            return distance <= range;
        }
        if (!summonEnragedWave && (!canHit(boss.position, player) || distance > 9.f))
        {
            return false;
        }
        if (summonEnragedWave || (!enraged && !record.firstWave && boss.bossAttackIndex >= 2))
        {
            boss.bossMove = Move::Summon;
            boss.bossTimer = .85f;
        }
        else
        {
            const bool ranged = distance > range || boss.bossAttackIndex % 2 == 1;
            boss.bossMove = ranged ? Move::Ranged : Move::Sting;
            boss.bossTimer = enraged ? .40f : .65f;
            ++boss.bossAttackIndex;
        }
        boss.bossAim = player;
        const Vec3 offset = player - boss.position;
        boss.yaw = std::atan2(offset.x, offset.z);
        scene.SetWorldYaw(scene.Find(boss.id)->Id(), boss.yaw);
        return true;
    }

    boss.bossTimer -= seconds;
    if (boss.bossTimer > 0.f)
    {
        return true;
    }
    if (boss.bossMove == Move::Summon)
    {
        auto& record = boss.debugBoss ? debugBossRecord : seasonalBosses[bee ? 0 : 1];
        if (enraged)
        {
            record.enragedWave = true;
            boss.pendingMinions = 5;
        }
        else
        {
            record.firstWave = true;
            boss.pendingMinions = 2;
        }
    }
    else if (boss.bossMove == Move::Ranged)
    {
        if (bee)
        {
            boss.shotTime = 1.f;
            boss.shotOrigin = boss.position;
            boss.shotHit = false;
        }
        else if ((boss.debugBoss || OutsideVillageMap(boss.bossAim)) && canHit(boss.position, boss.bossAim))
        {
            boss.poisonFlight = HumanNPC::PoisonFlightSeconds;
            boss.shotOrigin = boss.position;
        }
    }
    else
    {
        const Vec3 forward{std::sin(boss.yaw), 0, std::cos(boss.yaw)};
        const Vec3 offset = player - boss.position;
        const float reach = bee ? 5.5f : enraged ? 4.5f : 4.f;
        const float along = offset.x * forward.x + offset.z * forward.z;
        if (!bee && canHit(boss.position, player) && along >= -.3f && along <= reach &&
            Distance(offset, forward * along) <= .8f)
        {
            damage += attack;
            if (playerPoisoned)
            {
                *playerPoisoned = true;
            }
        }
        if (bee)
        {
            boss.dashRemaining = reach;
            boss.shotHit = false;
        }
    }
    boss.bossMove = Move::Ready;
    boss.bossRecovery = enraged ? .85f : 1.45f;
    return true;
}

HumanNPC* InfiniteWorldManager::NearestHuntTarget(Vec3 position, const SceneGraph& scene)
{
    const auto center = Coordinate(position);
    HumanNPC* target = nullptr;
    float range = 14.f;
    for (int z = center.z - 1; z <= center.z + 1; ++z)
    {
        for (int x = center.x - 1; x <= center.x + 1; ++x)
        {
            const auto chunk = active.find({x, z});
            if (chunk == active.end())
            {
                continue;
            }
            for (auto& monster : chunk->second.humans)
            {
                const float distance = Distance(position, monster.position);
                const auto* actor = scene.Find(monster.id);
                if (monster.role == HumanRole::Hunter && !monster.seasonalBoss && !monster.bossMinion &&
                    monster.health > 0 && distance < range && actor && scene.IsActive(actor->Id()) &&
                    ClearHumanPath(position, monster.position, scene))
                {
                    target = &monster;
                    range = distance;
                }
            }
        }
    }
    return target;
}

int InfiniteWorldManager::UpdateHumans(float seconds,
                                       Vec3 player,
                                       bool playerAlive,
                                       SceneGraph& scene,
                                       float vision,
                                       const std::function<void(MonsterSpecies, Vec3)>& onVenomKill,
                                       const std::function<void(MonsterSpecies, bool, Vec3)>& onAttack,
                                       const std::string& dialogueResidentId,
                                       const std::vector<ResidentCombatTarget>& residents,
                                       const std::function<bool(size_t, int, const HumanNPC&)>& onResidentHit,
                                       const MonsterGrowthObserver& onGrowth,
                                       bool* playerPoisoned,
                                       const std::function<void(const HumanNPC&)>& onSeasonalBossDefeated,
                                       const std::function<void(const HumanNPC&, const HumanNPC&, bool)>& onResidentCombat,
                                       const std::function<bool(Vec3, Vec3, Vec3&, ResourceItem&)>& onDroppedSupply)
{
    CpuScope scope(CpuMetric::HumanAI);
    if (!std::isfinite(seconds) || seconds <= 0)
        return 0;
    const auto& climate = TimeWeatherManager::Instance().State();
    const bool night = climate.isNight;
    int damage = 0, routes = 2, forageSearches = 2, count = 0, simulated = 0;
    bool playerInDanger = playerAlive && OutsideVillageMap(player);
    bossSpawnScan -= seconds;
    if (playerAlive && playerPoisoned && bossSpawnScan <= 0.f)
    {
        UpdateSeasonalBosses(player, scene);
        bossSpawnScan = .25f;
    }
    constexpr float simulationRange = 60.f;
    constexpr float encounterRange = HunterNPC::AwarenessRange;
    std::vector<HumanNPC*> nearbyMonsters;
    std::vector<HumanNPC*> nearbyResidents;
    std::map<ChunkCoordinate, Vec3> villageRefuges;
    const auto protectedVillage = [&](const HumanNPC& resident)
    {
        const auto homeChunk = active.find(Coordinate(resident.home));
        if (resident.villageSlot < 0 || homeChunk == active.end() || homeChunk->second.village.houses.empty())
        {
            return false;
        }
        const Vec3 offset = resident.position - homeChunk->second.village.center;
        const auto* economy = VillageEconomyAt(homeChunk->first);
        const int radius = economy && economy->funds.fundedProjects >= WorldDevelopment::VillageExpansionStage
            ? StreamVillage::ExpandedPavingRadius : StreamVillage::InitialPavingRadius;
        const float edge = (radius + .5f) * StreamVillage::PavingStep;
        return std::abs(offset.x) <= edge && std::abs(offset.z) <= edge;
    };
    const auto sheltered = [&](const HumanNPC& resident)
    {
        if (resident.villageDefense.Withdrawing(spawnClock))
        {
            return true;
        }
        if (!resident.villageDefense.retreating)
        {
            return false;
        }
        const auto refuge = villageRefuges.find(Coordinate(resident.home));
        return refuge != villageRefuges.end() &&
               Distance(resident.position, refuge->second) <= WorldDevelopment::VillageRefugeRadius;
    };
    for (auto& chunk : active)
    {
        for (auto& boss : chunk.second.humans)
        {
            if (boss.health > 0 && boss.pendingMinions > 0)
            {
                const unsigned wave = boss.pendingMinions;
                boss.pendingMinions = 0;
                SpawnBossMinions(chunk.second, boss, scene, wave);
                break;
            }
        }
        for (auto& monster : chunk.second.humans)
        {
            if (monster.role == HumanRole::Civilian && monster.health > 0 &&
                monster.villageSlot == static_cast<int>(StreamVillage::MayorSlot))
            {
                villageRefuges.emplace(chunk.first, monster.home);
            }
            if (monster.role == HumanRole::Hunter && !monster.seasonalBoss && !monster.bossMinion && monster.health > 0 &&
                Distance(player, monster.position) <= simulationRange + encounterRange)
            {
                nearbyMonsters.push_back(&monster);
            }
            else if (monster.role == HumanRole::Civilian && monster.health > 0 &&
                     Distance(player, monster.position) <= simulationRange + HunterNPC::ChaseRange * MonsterPursuitScale(20.f))
            {
                nearbyResidents.push_back(&monster);
            }
        }
    }
    for (auto& chunk : active)
    {
        int villageDutyCount = 0;
        for (auto& npc : chunk.second.humans)
        {
            npc.moving = false;
            npc.hitFlash = std::max(0.f, npc.hitFlash - seconds);
            npc.forage.wait = std::max(0.f, npc.forage.wait - seconds);
            npc.forage.blockedTime = std::max(0.f, npc.forage.blockedTime - seconds);
            npc.forage.collected = std::max(0.f, npc.forage.collected - seconds);
            bool onVillageRound = false;
            if (npc.role == HumanRole::Civilian)
            {
                npc.retaliationCooldown = std::max(0.f, npc.retaliationCooldown - seconds);
                AnimalNPC resident;
                resident.species = chunk.second.biome == Biome::Forest ? AnimalSpecies::Bear :
                                   chunk.second.biome == Biome::Desert ? AnimalSpecies::Meerkat : AnimalSpecies::Rabbit;
                const bool onSchedule = resident.Active(climate);
                const bool mayor = npc.villageSlot == static_cast<int>(StreamVillage::MayorSlot);
                if (npc.villageSlot >= 0 && !mayor)
                {
                    npc.villageDefense.UpdateRetreat(npc.health, npc.MaxHealth(), spawnClock);
                }
                const bool dutyHours = !onSchedule || climate.HasPrecipitation();
                const bool onDuty = npc.health > 0 && npc.villageSlot >= 0 && !mayor && dutyHours &&
                                    villageDutyCount < WorldDevelopment::VillageDutyResidents;
                villageDutyCount += onDuty;
                onVillageRound = (mayor || onDuty) && dutyHours;
                if (Actor* residentActor = scene.Find(npc.id))
                {
                    residentActor->SetActive(npc.health > 0 &&
                                             (mayor || onDuty || onSchedule || npc.villageDefense.retreating ||
                                              npc.id == dialogueResidentId));
                }
            }
            npc.beeDeathRemaining = std::max(0.f, npc.beeDeathRemaining - seconds);
            if (npc.health <= 0)
            {
                npc.attackProjectile = {};
            }
            if (npc.health > 0)
                ++count;
            Actor* actor = scene.Find(npc.id);
            if (!actor || !scene.IsActive(actor->Id()) || npc.health <= 0)
            {
                if (npc.facilityRest.prop >= 0)
                {
                    npc.facilityRest.End();
                }
                continue;
            }
            if (npc.venom.remaining > 0)
            {
                npc.health = std::max(0, npc.health - npc.venom.Tick(seconds));
                if (npc.health == 0)
                {
                    npc.beeDeathRemaining = npc.species == MonsterSpecies::Bee ? HumanNPC::BeeDeathSeconds : 0;
                    actor->SetActive(false);
                    ScheduleMonsterRespawn(npc);
                    if (npc.seasonalBoss)
                    {
                        RecordSeasonalBossHealth(npc);
                        if (onSeasonalBossDefeated && !npc.debugBoss)
                        {
                            onSeasonalBossDefeated(npc);
                        }
                    }
                    else if (onVenomKill && !npc.bossMinion)
                    {
                        onVenomKill(npc.species, npc.position);
                    }
                    if (!npc.seasonalBoss && !npc.bossMinion)
                    {
                        changedHumans[npc.id] = npc;
                    }
                    continue;
                }
                if (npc.seasonalBoss)
                {
                    RecordSeasonalBossHealth(npc);
                }
                else if (!npc.bossMinion)
                {
                    changedHumans[npc.id] = npc;
                }
            }
            const auto applyAttack = [&](const ResidentCombatTarget* centralHit, HumanNPC* actorHit,
                                         bool playerHit)
            {
                const int baseAttack = MonsterAttackDamage(npc.species) + npc.growth.AttackBonus();
                const int attack = MonsterDamageForTime(npc.bossMinion ? (baseAttack + 1) / 2 : baseAttack, night);
                bool defeated = actorHit && actorHit->role == HumanRole::Hunter
                    ? DamageMonster(actorHit->id, attack, scene, false)
                    : centralHit && onResidentHit ? onResidentHit(centralHit->index, attack, npc) : false;
                if (actorHit && actorHit->role == HumanRole::Civilian)
                {
                    auto& resident = *actorHit;
                    if (sheltered(resident))
                    {
                        return;
                    }
                    if (protectedVillage(resident))
                    {
                        if (!resident.villageDefense.Allows(npc.id, spawnClock))
                        {
                            return;
                        }
                        resident.villageDefense.Claim(npc.id, spawnClock);
                    }
                    if (resident.facilityRest.prop >= 0)
                    {
                        resident.facilityRest.End();
                    }
                    if (onResidentCombat && resident.retaliateAgainst != npc.id)
                    {
                        onResidentCombat(resident, npc, false);
                    }
                    const auto* homeEconomy = VillageEconomyAt(Coordinate(resident.home));
                    const bool equippedArmor = homeEconomy && resident.villageSlot >= 0 &&
                                               homeEconomy->workers[resident.villageSlot].armor;
                    const int equipmentArmor = WorldDevelopment::ResidentArmorBonus(equippedArmor);
                    const auto profession = resident.Profession();
                    const int armor = WorldDevelopment::ScaleResidentDefense(equipmentArmor, profession);
                    if (profession != WorldDevelopment::ResidentProfession::Mayor)
                    {
                        resident.health = std::max(0, resident.health - std::max(1, attack - armor));
                    }
                    resident.hitFlash = HumanNPC::HitStunSeconds;
                    resident.retaliateAgainst = npc.id;
                    if (resident.villageSlot >= 0)
                    {
                        resident.villageDefense.UpdateRetreat(resident.health, resident.MaxHealth(), spawnClock);
                        const auto village = active.find(Coordinate(resident.home));
                        if (village != active.end())
                        {
                            for (auto& ally : village->second.humans)
                            {
                                if (ally.villageSlot == static_cast<int>(StreamVillage::MayorSlot) && ally.health > 0 &&
                                    ally.retaliateAgainst.empty() && Distance(ally.position, resident.position) <= 12.f)
                                {
                                    ally.retaliateAgainst = npc.id;
                                    break;
                                }
                            }
                        }
                    }
                    defeated = resident.health == 0;
                    if (defeated)
                    {
                        if (resident.villageSlot < 0)
                        {
                            ScheduleMonsterRespawn(resident);
                        }
                        scene.Find(resident.id)->SetActive(false);
                    }
                    changedHumans[resident.id] = resident;
                }
                if (defeated)
                {
                    AwardWorldActorGrowth(npc, WorldDevelopment::LifeEvent::OpponentDefeated, onGrowth);
                }
                if (playerHit)
                {
                    damage += attack;
                }
            };
            auto& projectile = npc.attackProjectile;
            const bool bee = npc.species == MonsterSpecies::Bee;
            const bool scorpion = npc.species == MonsterSpecies::Scorpion;
            const float shotRange = bee ? 8.f : 7.f;
            if (projectile.remainingRange > 0.f)
            {
                const float step = std::min(projectile.remainingRange, seconds * (bee ? 32.f : 26.f));
                const ResidentCombatTarget* intendedResident = nullptr;
                HumanNPC* intendedActor = nullptr;
                Vec3 hitPosition = player;
                bool canHit = playerInDanger;
                if (projectile.resident >= 0)
                {
                    const auto found = std::find_if(residents.begin(), residents.end(), [&](const auto& resident)
                    {
                        return resident.index == static_cast<size_t>(projectile.resident);
                    });
                    canHit = found != residents.end();
                    if (canHit)
                    {
                        intendedResident = &*found;
                        hitPosition = found->position;
                    }
                }
                else if (!projectile.actorId.empty())
                {
                    intendedActor = FindHuman(projectile.actorId);
                    const auto* hitActor = scene.Find(projectile.actorId);
                    canHit = intendedActor && intendedActor->health > 0 && hitActor &&
                             scene.IsActive(hitActor->Id());
                    if (canHit)
                    {
                        hitPosition = intendedActor->position;
                    }
                }
                hitPosition.y = projectile.position.y;
                const Vec3 offset = hitPosition - projectile.position;
                const float along = offset.x * projectile.direction.x + offset.z * projectile.direction.z;
                const float contact = std::max(0.f, std::min(along, step));
                const Vec3 closestPoint = projectile.position + projectile.direction * contact;
                const bool hit = canHit && Distance(closestPoint, hitPosition) <= (bee ? .72f : .92f);
                const Vec3 next = hit ? closestPoint : projectile.position + projectile.direction * step;
                if (!ClearHumanPath(projectile.position, next, scene))
                {
                    projectile = {};
                }
                else if (hit)
                {
                    applyAttack(intendedResident, intendedActor, !intendedResident && !intendedActor);
                    projectile = {};
                }
                else
                {
                    projectile.position = next;
                    projectile.remainingRange -= step;
                }
            }
            if ((!npc.seasonalBoss && npc.hitFlash > 0.f) ||
                npc.id == dialogueResidentId || Distance(player, npc.position) > simulationRange)
            {
                if (npc.facilityRest.prop >= 0)
                {
                    npc.facilityRest.End();
                }
                continue;
            }
            ++simulated;
            const auto previousBossMove = npc.bossMove;
            const bool canTargetPlayer = playerInDanger || (npc.debugBoss && playerAlive);
            if (npc.seasonalBoss &&
                UpdateSeasonalBoss(npc, seconds, player, canTargetPlayer, scene, damage, playerPoisoned))
            {
                if (onAttack && previousBossMove != HumanNPC::BossMove::Ready &&
                    npc.bossMove == HumanNPC::BossMove::Ready)
                {
                    onAttack(npc.species, false, npc.position);
                }
                continue;
            }
            npc.fear = std::max(0.f, npc.fear - seconds);
            npc.socialCooldown = std::max(0.f, npc.socialCooldown - seconds);
            const float combatGrowth = npc.CombatGrowth();
            const float rangeScale = MonsterPursuitScale(combatGrowth);
            const float attackTime = seconds * MonsterAttackRate(npc.species, combatGrowth);
            const float chaseLimit = HunterNPC::ChaseRange * rangeScale;
            const float pursuitHomeLimit = HunterNPC::HomeRange * rangeScale;
            const float previousCooldown = npc.attackCooldown;
            npc.attackCooldown = std::max(0.f, npc.attackCooldown - attackTime);
            const float remainingCooldown = npc.attackCooldown;
            npc.decisionTimer -= seconds;
            npc.routeTimer -= seconds;
            npc.villageWorkRetry = std::max(0.f, npc.villageWorkRetry - seconds);
            npc.rivalryRetry = std::max(0.f, npc.rivalryRetry - seconds);
            const ResidentCombatTarget* residentTarget = nullptr;
            HumanNPC* monsterTarget = nullptr;
            HumanNPC* streamResidentTarget = nullptr;
            constexpr float closeRivalRange = 3.f;
            const float recoveryEnd = npc.species == MonsterSpecies::Bee ? HumanNPC::BeeRecoveryEnd :
                                      HumanNPC::ScorpionRecoveryEnd;
            const bool attackCommitted = npc.species == MonsterSpecies::Pillbug
                                             ? npc.pillbug.phase != PillbugAttack::Phase::Ready
                                             : previousCooldown > recoveryEnd;
            const float playerDistance = Distance(player, npc.position);
            const bool playerVisible = npc.role == HumanRole::Hunter && canTargetPlayer &&
                playerDistance <= (npc.state == HumanState::Chase ? chaseLimit : vision * rangeScale) &&
                Distance(player, npc.home) <= pursuitHomeLimit &&
                (npc.state == HumanState::Chase || ClearHumanPath(npc.position, player, scene));
            const float residentRange = npc.state == HumanState::Chase ? chaseLimit : encounterRange * rangeScale;
            float closest = playerVisible && !attackCommitted ? playerDistance : residentRange;
            if (npc.role == HumanRole::Hunter && !npc.seasonalBoss && !npc.bossMinion &&
                onResidentHit && (!attackCommitted || npc.attackMonster.empty()))
            {
                for (const auto& resident : residents)
                {
                    if (attackCommitted && npc.attackResident != static_cast<int>(resident.index))
                    {
                        continue;
                    }
                    const float distance = Distance(resident.position, npc.position);
                    if ((!resident.protection || resident.protection->Allows(npc.id, spawnClock)) &&
                        (attackCommitted || distance < closest) && distance < residentRange &&
                        (OutsideVillageMap(resident.position) ||
                         std::max(std::abs(resident.position.x), std::abs(resident.position.z)) >=
                             GeneratedWorld::HalfSize - 1.5f) &&
                        Distance(resident.position, npc.home) <= pursuitHomeLimit)
                    {
                        closest = distance;
                        residentTarget = &resident;
                    }
                }
            }
            if (npc.role == HumanRole::Hunter && !npc.seasonalBoss && !npc.bossMinion &&
                (!attackCommitted || !npc.attackMonster.empty()))
            {
                for (auto* resident : nearbyResidents)
                {
                    const float distance = Distance(npc.position, resident->position);
                    const auto* residentActor = scene.Find(resident->id);
                    if (resident->health > 0 && !sheltered(*resident) &&
                        (!protectedVillage(*resident) || resident->villageDefense.Allows(npc.id, spawnClock)) &&
                        resident->id != dialogueResidentId && residentActor &&
                        scene.IsActive(residentActor->Id()) && distance < residentRange &&
                        (attackCommitted ? npc.attackMonster == resident->id : distance < closest) &&
                        Distance(resident->position, npc.home) <= pursuitHomeLimit)
                    {
                        closest = distance;
                        residentTarget = nullptr;
                        streamResidentTarget = resident;
                    }
                }
            }
            if (npc.role == HumanRole::Hunter && !npc.seasonalBoss && !npc.bossMinion &&
                !residentTarget && !streamResidentTarget &&
                (attackCommitted ? !npc.attackMonster.empty() : !playerVisible))
            {
                for (auto* other : nearbyMonsters)
                {
                    if (other->species == npc.species || other->health <= 0 ||
                        (attackCommitted && other->id != npc.attackMonster))
                    {
                        continue;
                    }
                    const float distance = Distance(other->position, npc.position);
                    if (distance >= encounterRange ||
                        (!attackCommitted && (distance >= std::min(closest, playerVisible ? playerDistance : encounterRange) ||
                                              Distance(other->position, npc.home) > 27.f ||
                                              (distance > closeRivalRange &&
                                               (npc.forage.target >= 0 || npc.rivalryRetry > 0.f)))))
                    {
                        continue;
                    }
                    const auto* otherActor = scene.Find(other->id);
                    if (otherActor && scene.IsActive(otherActor->Id()) &&
                        ClearHumanPath(npc.position, other->position, scene))
                    {
                        closest = distance;
                        monsterTarget = other;
                        residentTarget = nullptr;
                    }
                }
            }
            if (monsterTarget && !attackCommitted && closest > closeRivalRange)
            {
                const auto center = Coordinate(npc.position);
                for (int z = center.z - 1; z <= center.z + 1 && monsterTarget; ++z)
                {
                    for (int x = center.x - 1; x <= center.x + 1 && monsterTarget; ++x)
                    {
                        const auto nearby = active.find({x, z});
                        if (nearby != active.end() &&
                            std::any_of(nearby->second.resources.begin(), nearby->second.resources.end(),
                                [&](const StreamResource& resource)
                                {
                                    return !resource.loose && resource.harvest.AvailableForLifeForage(false) &&
                                           Distance(npc.position, resource.harvest.position) < 25.f &&
                                           Distance(npc.home, resource.harvest.position) < 24.f;
                                }))
                        {
                            monsterTarget = nullptr;
                        }
                    }
                }
                if (!monsterTarget)
                {
                    npc.rivalryRetry = 1.f;
                }
            }
            const Vec3 target = streamResidentTarget ? streamResidentTarget->position
                              : monsterTarget ? monsterTarget->position
                              : residentTarget ? residentTarget->position : player;
            const bool targetsPlayer = canTargetPlayer &&
                                       (!attackCommitted || (npc.attackResident < 0 && npc.attackMonster.empty()));
            const bool targetInDanger = streamResidentTarget || monsterTarget || residentTarget || targetsPlayer;
            const bool visible = npc.role == HumanRole::Hunter && targetInDanger &&
                                 Distance(target, npc.position) <= chaseLimit &&
                                 (streamResidentTarget || monsterTarget || residentTarget || playerVisible);
            const auto forageDay = static_cast<std::int64_t>(
                spawnClock / TimeWeatherManager::Instance().Settings().secondsPerDay);
            const bool chooseForage = npc.decisionTimer <= 0.f;
            const auto lockAttackTarget = [&]
            {
                npc.attackResident = residentTarget ? static_cast<int>(residentTarget->index) : -1;
                npc.attackMonster = streamResidentTarget ? streamResidentTarget->id
                                  : monsterTarget ? monsterTarget->id : std::string{};
            };
            if (npc.role == HumanRole::Hunter)
                HunterNPC::Think(npc, target, targetInDanger, visible,
                                 (streamResidentTarget || monsterTarget || residentTarget) ? encounterRange : vision);
            else if (npc.villageDefense.retreating && villageRefuges.count(chunk.first))
            {
                const Vec3 refuge = villageRefuges.at(chunk.first);
                npc.state = HumanState::Return;
                npc.speed = 4.f;
                npc.goal = refuge;
                if (Distance(npc.position, refuge) <= WorldDevelopment::VillageRefugeRadius)
                {
                    npc.goal = npc.waypoint = npc.position;
                    npc.villageDefense.Recover(npc.health, npc.MaxHealth(), seconds);
                    if (!npc.villageDefense.retreating)
                    {
                        npc.retaliateAgainst.clear();
                        npc.state = HumanState::Wander;
                        npc.decisionTimer = 0.f;
                    }
                    changedHumans[npc.id] = npc;
                }
            }
            else
            {
                CivilianNPC::Think(npc, player);
                auto* attacker = npc.retaliateAgainst.empty() ? nullptr : FindHuman(npc.retaliateAgainst);
                if (!attacker && npc.retaliateAgainst.empty() && npc.rivalryRetry <= 0.f &&
                    npc.fear <= 0.f && !TimeWeatherManager::Instance().State().HasPrecipitation() &&
                    VillageProfession(npc) ==
                        WorldDevelopment::ResidentProfession::WanderingHunter)
                {
                    npc.rivalryRetry = 1.f;
                    attacker = NearestHuntTarget(npc.position, scene);
                    if (attacker && Distance(attacker->position, npc.home) <= 25.f)
                    {
                        npc.retaliateAgainst = attacker->id;
                    }
                    else
                    {
                        attacker = nullptr;
                    }
                }
                if (attacker && attacker->health > 0 && Distance(npc.position, attacker->position) <= 16.f)
                {
                    npc.state = HumanState::Chase;
                    npc.goal = attacker->position;
                    npc.speed = 2.3f;
                    if (Distance(npc.position, attacker->position) <= ResidentStrikeReach &&
                        ClearHumanPath(npc.position, attacker->position, scene))
                    {
                        npc.goal = npc.waypoint = npc.position;
                        if (npc.retaliationCooldown <= 0.f)
                        {
                            const Vec3 direction = attacker->position - npc.position;
                            if (Distance(direction, {}) > .001f)
                            {
                                npc.yaw = std::atan2(direction.x, direction.z);
                                scene.SetWorldYaw(actor->Id(), npc.yaw);
                            }
                            const auto profession = npc.Profession();
                            npc.retaliationCooldown = ResidentStrikeInterval(npc.growth.Level(), profession);
                            const int before = attacker->health;
                            const auto* economy = VillageEconomyAt(chunk.first);
                            const int equipped = economy && npc.villageSlot >= 0 &&
                                                 economy->workers[npc.villageSlot].weapon ? 6 : 0;
                            const int weapon = profession == WorldDevelopment::ResidentProfession::Mayor
                                ? WorldDevelopment::MayorAttackBonus
                                : WorldDevelopment::ResidentWeaponBonus(npc.growth.Level()) + equipped;
                            const int damage = WorldDevelopment::ScaleResidentStat(6 + npc.growth.AttackBonus() + weapon,
                                WorldDevelopment::ProfessionStats(profession).monsterDamage);
                            const bool defeated = DamageMonster(attacker->id, damage, scene, false);
                            if (onResidentCombat && attacker->health < before)
                            {
                                onResidentCombat(npc, *attacker, true);
                            }
                            if (defeated)
                            {
                                AwardWorldActorGrowth(npc, WorldDevelopment::LifeEvent::OpponentDefeated, onGrowth);
                            }
                        }
                    }
                }
                else if (!npc.retaliateAgainst.empty())
                {
                    npc.retaliateAgainst.clear();
                    npc.state = HumanState::Wander;
                    npc.decisionTimer = 0.f;
                }
            }
            const bool guidanceSite = tutorialGuidance && chunk.second.coordinate.x == 3 &&
                                      chunk.second.coordinate.z == 1;
            const bool canForage = !npc.seasonalBoss && !npc.bossMinion && !guidanceSite && !onVillageRound &&
                                   !attackCommitted && npc.state == HumanState::Wander &&
                                   (npc.role == HumanRole::Hunter ||
                                    !TimeWeatherManager::Instance().State().HasPrecipitation());
            const bool canPatrol = canForage && npc.role == HumanRole::Hunter && npc.lastForageDay != forageDay;
            if (!canForage)
            {
                npc.forage.Cancel();
                npc.patrolGoal = false;
            }
            const bool villageResident = canForage && npc.villageSlot >= 0;
            if (!villageResident && npc.facilityRest.prop >= 0)
            {
                npc.facilityRest.End();
            }
            const bool needsRecovery = villageResident && ResidentNeedsRecovery(npc.health, npc.MaxHealth());
            const bool canTryVillageWork = villageResident && npc.villageWorkRetry <= 0.f;
            const bool seekingFood = needsRecovery && canTryVillageWork &&
                UpdateVillageWork(chunk.second, npc, scene, forageDay, onGrowth, true);
            if (seekingFood)
            {
                npc.forage.Cancel();
            }
            const bool restingToRecover = needsRecovery && !seekingFood &&
                UpdateVillageRest(chunk.second, npc, scene, seconds);
            const bool usingStation = seekingFood ||
                (!restingToRecover && canTryVillageWork && UpdateVillageWork(chunk.second, npc, scene, forageDay, onGrowth));
            const bool gardening = villageResident && !needsRecovery && !usingStation &&
                npc.Profession() == WorldDevelopment::ResidentProfession::Herbalist &&
                UpdateVillageGarden(chunk.second, npc, scene, seconds, onGrowth);
            if (!gardening && npc.gardenDuty.active)
            {
                npc.gardenDuty.Reset(12.f);
            }
            const bool doingVillageWork = usingStation || restingToRecover || gardening;
            if (doingVillageWork && !restingToRecover && npc.facilityRest.prop >= 0)
            {
                npc.facilityRest.End();
            }
            auto* worker = villageResident ? &villageEconomies[chunk.first].workers[npc.villageSlot] : nullptr;
            Vec3 droppedPoint;
            ResourceItem dropped = ResourceItem::Count;
            const bool pickingUp = !doingVillageWork && worker && worker->item == ResourceItem::Count &&
                                   onDroppedSupply && onDroppedSupply(npc.position, npc.home, droppedPoint, dropped);
            if (pickingUp)
            {
                if (npc.facilityRest.prop >= 0)
                {
                    npc.facilityRest.End();
                }
                npc.forage.Cancel();
                if (dropped != ResourceItem::Count)
                {
                    worker->item = dropped;
                    worker->cargo = ResidentCargo::Gathered;
                    npc.forage.Finish(dropped, false);
                    npc.goal = npc.waypoint = npc.position;
                    AwardWorldActorGrowth(npc, WorldDevelopment::LifeEvent::ResourceCollected, onGrowth);
                }
                else
                {
                    npc.goal = npc.waypoint = droppedPoint;
                    npc.speed = 1.85f;
                }
            }
            const auto profession = villageResident ? VillageProfession(npc) : WorldDevelopment::ResidentProfession::None;
            const bool hasTradeTool = worker &&
                ((profession == WorldDevelopment::ResidentProfession::Carpenter && worker->axe) ||
                 (profession == WorldDevelopment::ResidentProfession::Mason && worker->pickaxe));
            const bool tradeGathering = !doingVillageWork && !pickingUp && hasTradeTool &&
                npc.expedition.phase == ResidentExpedition::Phase::None &&
                UpdateLifeForage(npc, scene, forageDay, seconds, forageSearches, onGrowth, worker);
            if (tradeGathering && npc.facilityRest.prop >= 0)
            {
                npc.facilityRest.End();
            }
            const bool scouting = !doingVillageWork && !pickingUp && !tradeGathering && villageResident &&
                UpdateVillageExpedition(chunk.second, npc, scene, forageDay, seconds);
            if (scouting && npc.facilityRest.prop >= 0)
            {
                npc.facilityRest.End();
            }
            const bool atFacility = !doingVillageWork && !pickingUp && !tradeGathering && !scouting && villageResident &&
                !needsRecovery && UpdateVillageRest(chunk.second, npc, scene, seconds);
            const bool foraging = doingVillageWork || pickingUp || tradeGathering || scouting || atFacility || (canForage &&
                                  UpdateLifeForage(npc, scene, forageDay, seconds, forageSearches, onGrowth, worker));
            if (foraging)
            {
                npc.patrolGoal = false;
            }
            if (residentTarget && npc.state == HumanState::Chase && !OutsideVillageMap(target))
            {
                // Aim for the outside edge when the resident is still on the central side.
                constexpr float edge = GeneratedWorld::HalfSize + .25f;
                if (std::abs(target.x) >= std::abs(target.z))
                {
                    npc.goal.x = std::copysign(edge, target.x);
                }
                else
                {
                    npc.goal.z = std::copysign(edge, target.z);
                }
            }
            if (guidanceSite && npc.retaliateAgainst.empty())
            {
                npc.goal = npc.waypoint = npc.home;
            }
            if (onVillageRound && !npc.villageDefense.retreating && npc.retaliateAgainst.empty())
            {
                const Vec3 waypoint = WorldDevelopment::VillageDutyWaypoint(
                    npc.home, spawnClock, static_cast<size_t>(npc.villageSlot));
                npc.goal = scene.Blocks(waypoint) ? npc.home : waypoint;
            }
            Vec3 fromHome = npc.goal - npc.home;
            float homeDistance = Distance(fromHome, {});
            const bool explorer = npc.villageSlot >= 0 && WorldDevelopment::ExploresForVillage(VillageProfession(npc));
            const bool roamingMonster = npc.role == HumanRole::Hunter && !npc.seasonalBoss && !npc.bossMinion;
            const float homeRange = roamingMonster ? pursuitHomeLimit :
                                    explorer ? 50.f : gardening ? VillageGardenDuty::SearchRadius : 25.f;
            if (homeDistance > homeRange)
            {
                npc.goal = npc.home + fromHome * (homeRange / homeDistance);
            }

            auto walkable = [&](Vec3 point)
            {
                return (npc.debugBoss || (OutsideVillageMap(point) && Loaded(point))) &&
                       Distance(point, npc.home) <= homeRange + 1.f && !scene.Blocks(point);
            };
            if (npc.species == MonsterSpecies::Pillbug)
            {
                using Phase = PillbugAttack::Phase;
                auto& attack = npc.pillbug;
                const float elapsed = std::min(attackTime, attack.remaining);
                attack.remaining -= elapsed;
                const Vec3 facing = target - npc.position;
                if (attack.phase == Phase::Ready && npc.state == HumanState::Chase && visible &&
                    Distance(facing, {}) <= PillbugAttack::ChargeRange &&
                    ClearHumanPath(npc.position, target, scene))
                {
                    attack = {};
                    lockAttackTarget();
                    attack.phase = Phase::Curling;
                    attack.remaining = PillbugAttack::CurlSeconds;
                    if (Distance(facing, {}) > .001f)
                    {
                        npc.yaw = std::atan2(facing.x, facing.z);
                        scene.SetWorldYaw(actor->Id(), npc.yaw);
                    }
                    continue;
                }
                if (attack.phase == Phase::Curling)
                {
                    if (attack.remaining <= 0)
                    {
                        attack.phase = Phase::Rolling;
                        attack.remaining = PillbugAttack::RollSeconds;
                        if (onAttack)
                        {
                            onAttack(npc.species, true, npc.position);
                        }
                        Profiler::Add(PerfCounter::HumanAttacks);
                    }
                    continue;
                }
                if (attack.phase == Phase::Rolling)
                {
                    const Vec3 direction{std::sin(npc.yaw), 0, std::cos(npc.yaw)};
                    const float travel = elapsed * PillbugAttack::RollSpeed;
                    const int steps = std::max(1, int(std::ceil(travel / .2f)));
                    const float step = travel / steps;
                    for (int i = 0; i < steps && step > 0; ++i)
                    {
                        const Vec3 next = npc.position + direction * step;
                        if (!OutsideVillageMap(next) || !Loaded(next) ||
                            Distance(next, npc.home) > homeRange + 1.f || scene.Blocks(next, .45f))
                        {
                            attack.remaining = 0;
                            break;
                        }
                        npc.position = next;
                        attack.rollDistance += step;
                        if (targetInDanger && !attack.landedHit && Distance(next, target) <= 1.15f &&
                            ClearHumanPath(next, target, scene))
                        {
                            applyAttack(residentTarget, streamResidentTarget ? streamResidentTarget : monsterTarget,
                                        !residentTarget && !streamResidentTarget && !monsterTarget && targetsPlayer);
                            attack.landedHit = true;
                            if (onAttack)
                            {
                                onAttack(npc.species, false, npc.position);
                            }
                        }
                    }
                    scene.SetWorldPosition(actor->Id(), npc.position);
                    if (attack.remaining <= 0)
                    {
                        attack.phase = Phase::Uncurling;
                        attack.remaining = PillbugAttack::UncurlSeconds;
                        attack.restAngle = std::remainder(attack.rollDistance / PillbugAttack::Radius,
                                                          6.2831853f);
                    }
                    continue;
                }
                if (attack.phase == Phase::Uncurling)
                {
                    if (attack.remaining <= 0)
                    {
                        attack = {};
                        npc.routeTimer = 0;
                    }
                    continue;
                }
                npc.speed = npc.state == HumanState::Chase ? 2.6f : 1.2f;
            }
            auto clearRoute = [&](Vec3 from, Vec3 to)
            {
                int steps = std::max(1, int(std::ceil(Distance(from, to) / .25f)));
                for (int i = 0; i <= steps; ++i)
                    if (!walkable(from + (to - from) * (float(i) / steps)))
                        return false;
                return true;
            };
            if (canPatrol && chooseForage)
            {
                npc.patrolGoal = false;
                if (!foraging)
                {
                    const Vec3 desired = npc.home;
                    float best = std::numeric_limits<float>::max();
                    for (const Vec3 site : chunk.second.tiles)
                    {
                        const float distance = Distance(npc.position, site);
                        const float score = Distance(site, desired);
                        if (distance >= 3.f && distance <= 12.f && score < best && clearRoute(npc.position, site))
                        {
                            npc.goal = site;
                            npc.patrolGoal = true;
                            best = score;
                        }
                    }
                    if (npc.patrolGoal)
                    {
                        npc.decisionTimer = std::max(npc.decisionTimer,
                                                     Distance(npc.position, npc.goal) / 1.2f + 1.f);
                        npc.routeTimer = 0.f;
                    }
                }
            }
            if (canForage && !foraging && !npc.patrolGoal && npc.role == HumanRole::Hunter)
            {
                npc.goal = npc.home;
            }
            const bool rangedAttack = npc.stabsSinceShot >= HumanNPC::StabsBeforeShot;
            const float attackRange = rangedAttack ? shotRange - 1.f : 1.8f;
            const bool attacking = !npc.seasonalBoss && (bee || scorpion) &&
                                   npc.role == HumanRole::Hunter && npc.state == HumanState::Chase &&
                                   visible && Distance(target, npc.position) <= attackRange &&
                                   ClearHumanPath(npc.position, target, scene);
            const bool stingAttack = (bee || scorpion) && previousCooldown > recoveryEnd;
            const bool needsMovement = !attacking && !stingAttack && Distance(npc.position, npc.goal) > .15f;
            const bool stalled = needsMovement && npc.moveStall >= MovementStallSeconds;
            if (!needsMovement)
            {
                npc.waypoint = npc.position;
            }
            else if ((npc.routeTimer <= 0 || stalled) && routes > 0)
            {
                --routes;
                Profiler::Add(PerfCounter::HumanRoutes);
                npc.routeTimer = .5f;
                if (stalled && !walkable(npc.position))
                {
                    const Vec3 exit = CollisionEscape(npc.position, walkable);
                    npc.position = npc.waypoint = exit;
                    scene.SetWorldPosition(actor->Id(), exit);
                }
                if (clearRoute(npc.position, npc.goal))
                    npc.waypoint = npc.goal;
                else
                {
                    npc.waypoint = NextStep(npc.position, npc.goal, walkable);
                    if (stalled && Distance(npc.position, npc.waypoint) <= .15f)
                    {
                        npc.waypoint = LocalDetour(npc.position, npc.goal, walkable);
                    }
                    if (stalled && foraging && npc.forage.target >= 0 &&
                        Distance(npc.position, npc.waypoint) <= .15f)
                    {
                        npc.blockedForageChunkX = npc.forageChunkX;
                        npc.blockedForageChunkZ = npc.forageChunkZ;
                        npc.forage.SkipBlockedTarget();
                    }
                }
                if (stalled)
                {
                    npc.moveStall = 0.f;
                    npc.routeTimer = .9f;
                    if (Distance(npc.position, npc.waypoint) <= .15f)
                    {
                        npc.decisionTimer = 0.f;
                    }
                }
            }
            const Vec3 delta = npc.waypoint - npc.position;
            const float length = Distance(delta, {});
            if (!attacking && !stingAttack && length > .01f)
            {
                const float moveScale = WorldDevelopment::ProfessionStats(npc.Profession()).moveSpeed / 100.f;
                const float speed = npc.speed * moveScale * MonsterMovementScale(combatGrowth) *
                                    (npc.Enraged() ? 1.45f : 1.f);
                Vec3 next = npc.position + delta * (std::min(length, speed * seconds) / length);
                // Check the whole segment as well as the endpoint: no boundary shortcuts.
                if (clearRoute(npc.position, next))
                {
                    npc.moving = Distance(npc.position, next) > .0001f;
                    npc.animationPhase += Distance(npc.position, next) * 4;
                    npc.position = next;
                    npc.yaw = std::atan2(delta.x, delta.z);
                    scene.SetWorldPosition(actor->Id(), next);
                    scene.SetWorldYaw(actor->Id(), npc.yaw);
                    if (canPatrol && npc.patrolGoal && !foraging && npc.moving && Distance(next, npc.goal) <= .12f)
                    {
                        npc.lastForageDay = forageDay;
                        npc.patrolGoal = false;
                        AwardWorldActorGrowth(npc, WorldDevelopment::LifeEvent::PatrolCompleted, onGrowth);
                    }
                }
                else
                    npc.waypoint = npc.position;
            }
            npc.moveStall = needsMovement && !npc.moving ? npc.moveStall + seconds : 0.f;
            if (gardening)
            {
                auto& duty = npc.gardenDuty;
                duty.stall = !npc.moving && Distance(npc.position, npc.goal) > .15f ? duty.stall + seconds : 0.f;
                if (duty.stall >= 3.f)
                {
                    duty.Reset(12.f);
                    npc.routeTimer = npc.decisionTimer = 0.f;
                }
            }
            if (usingStation && !npc.moving && Distance(npc.position, npc.goal) > .12f)
            {
                npc.villageWorkStall += seconds;
                if (npc.villageWorkStall >= 2.f)
                {
                    npc.villageWorkRetry = 5.f;
                    npc.villageWorkStall = 0.f;
                    npc.hasVillageWorkApproach = false;
                    npc.goal = npc.waypoint = npc.position;
                    npc.routeTimer = npc.decisionTimer = 0.f;
                }
            }
            else
            {
                npc.villageWorkStall = 0.f;
            }
            if (monsterTarget && !attackCommitted && !attacking && !npc.moving)
            {
                npc.rivalryStall += seconds;
                if (npc.rivalryStall >= 2.f)
                {
                    npc.rivalryRetry = 7.f;
                    npc.state = HumanState::Wander;
                    npc.decisionTimer = 0.f;
                    npc.rivalryStall = 0.f;
                }
            }
            else
            {
                npc.rivalryStall = 0.f;
            }
            if (attacking && previousCooldown <= recoveryEnd)
            {
                const Vec3 facing = target - npc.position;
                if (Distance(facing, {}) > .001f)
                {
                    npc.yaw = std::atan2(facing.x, facing.z);
                    scene.SetWorldYaw(actor->Id(), npc.yaw);
                }
                npc.attackCooldown = bee ? HumanNPC::BeeWindupStart : HumanNPC::ScorpionWindupStart;
                lockAttackTarget();
            }
            const float releaseAt = bee ? HumanNPC::BeeImpact : HumanNPC::ScorpionImpact;
            const bool release = (bee || scorpion) && previousCooldown > releaseAt &&
                                 remainingCooldown <= releaseAt;
            if (release && !rangedAttack)
            {
                ++npc.stabsSinceShot;
                if (visible && Distance(target, npc.position) <= (bee ? 2.15f : 1.8f) &&
                    ClearHumanPath(npc.position, target, scene))
                {
                    applyAttack(residentTarget, streamResidentTarget ? streamResidentTarget : monsterTarget,
                                !residentTarget && !streamResidentTarget && !monsterTarget && targetsPlayer);
                }
                if (onAttack)
                {
                    onAttack(npc.species, false, npc.position);
                }
                Profiler::Add(PerfCounter::HumanAttacks);
            }
            else if (release && visible && projectile.remainingRange <= 0.f)
            {
                npc.stabsSinceShot = 0;
                Vec3 direction = target - npc.position;
                direction.y = 0.f;
                const float distance = Distance(direction, {});
                if (distance > .001f)
                {
                    direction = direction * (1.f / distance);
                }
                else
                {
                    direction = {std::sin(npc.yaw), 0.f, std::cos(npc.yaw)};
                }
                projectile = {npc.position, direction, shotRange, npc.attackResident, npc.attackMonster};
                npc.yaw = std::atan2(direction.x, direction.z);
                scene.SetWorldYaw(actor->Id(), npc.yaw);
                if (onAttack)
                {
                    onAttack(npc.species, false, npc.position);
                }
                Profiler::Add(PerfCounter::HumanAttacks);
            }
            if (changedHumans.count(npc.id))
                changedHumans[npc.id] = npc;
        }
    }
    Profiler::Set(PerfCounter::HumanActive, count);
    Profiler::Set(PerfCounter::HumanSimulated, simulated);
    Profiler::Set(PerfCounter::HumanRecords, changedHumans.size());
    return damage;
}

std::string InfiniteWorldManager::NearestCivilian(Vec3 player, const SceneGraph& scene) const
{
    if (!OutsideVillageMap(player))
        return {};
    float nearest = 3.f;
    std::string result;
    for (const auto& chunk : active)
        for (const auto& npc : chunk.second.humans)
        {
            const Actor* actor = scene.Find(npc.id);
            float distance = Distance(player, npc.position);
            if (npc.role == HumanRole::Civilian && npc.health > 0 && actor && scene.IsActive(actor->Id()) &&
                distance < nearest && ClearHumanPath(player, npc.position, scene))
            {
                nearest = distance;
                result = npc.id;
            }
        }
    return result;
}

bool InfiniteWorldManager::GiftCivilian(const std::string& id, Inventory& inventory, int slot, int& gain)
{
    auto* resident = FindHuman(id);
    if (!resident || resident->role != HumanRole::Civilian || resident->health <= 0 || resident->fear > 0.f)
    {
        return false;
    }
    AnimalNPC preferences;
    preferences.species = StreamResidentSpecies(BiomeForChunk(seed, Coordinate(resident->home)));
    const int value = preferences.GiftValue(inventory.At(slot).item, TimeWeatherManager::Instance().State());
    if ((resident->amity >= 30 && value >= 0) || !inventory.RemoveOne(slot))
    {
        return false;
    }
    const int previous = resident->amity;
    const int scaled = value < 0 ? std::min(-1, value * 3 / 10) : std::max(1, value * 3 / 10);
    resident->amity = std::max(0, std::min(30, previous + scaled));
    gain = resident->amity - previous;
    changedHumans[id] = *resident;
    return true;
}

std::string InfiniteWorldManager::InteractHuman(const std::string& id,
                                                Vec3 player,
                                                Inventory& inventory,
                                                const SceneGraph& scene)
{
    CpuScope scope(CpuMetric::Interaction);
    HumanNPC* npc = FindHuman(id);
    const Actor* actor = scene.Find(id);
    if (!npc || npc->role != HumanRole::Civilian || npc->health <= 0 || !actor ||
        !scene.IsActive(actor->Id()) || !OutsideVillageMap(player) || Distance(player, npc->position) >= 3 ||
        !ClearHumanPath(player, npc->position, scene))
        return "주민에게 가까이 다가가 주세요.";
    if (npc->fear > 0)
        return "주민이 두려워하고 있습니다. 잠시 거리를 두어 주세요.";
    if (npc->socialCooldown > 0)
        return "잠시 기다린 뒤 다시 교감해 주세요.";
    npc->amity = std::min(30, npc->amity + 10);
    npc->socialCooldown = 5;
    std::string result = "교감 성공! 친밀도 " + std::to_string(npc->amity) + "/30";
    if (npc->amity >= 30 && !npc->rewarded)
    {
        if (inventory.Add(ResourceItem::ClimateHerb, 2))
        {
            npc->rewarded = true;
            result += " / 기후 약초 +2 (선택하면 60초 기후 보호)";
            Profiler::Add(PerfCounter::HumanRewards);
        }
        else
            result += " / 가방 공간을 비우고 다시 교감하면 보상을 받습니다.";
    }
    changedHumans[id] = *npc;
    return result;
}

bool InfiniteWorldManager::HitHuman(const std::string& id,
                                    Vec3 player,
                                    Vec3 head,
                                    std::uint64_t strike,
                                    int damage,
                                    StatComponent& stats,
                                    SceneGraph& scene,
                                    bool applyVenom)
{
    HumanNPC* npc = FindHuman(id);
    Actor* actor = scene.Find(id);
    if (!npc || npc->role != HumanRole::Hunter || !actor || !scene.IsActive(actor->Id()) || npc->health <= 0 || strike == 0 ||
        strike == npc->lastStrike || damage <= 0 || (!npc->debugBoss && !OutsideVillageMap(player)) ||
        !NeckActionComponent::Overlaps(head, npc->position + Vec3{0, npc->HitHeight(), 0}) ||
        !ClearHumanPath(player, npc->position, scene))
        return false;
    npc->lastStrike = strike;
    npc->health = std::max(0, npc->health - damage);
    npc->hitFlash = HumanNPC::HitStunSeconds / MonsterActionScale(npc->CombatGrowth());
    npc->attackCooldown = 0.f;
    npc->pillbug = {};
    if (applyVenom && npc->role == HumanRole::Hunter && npc->health > 0)
    {
        npc->venom.Apply();
    }
    if (npc->role == HumanRole::Civilian)
    {
        npc->fear = 8;
        npc->amity = std::max(0, npc->amity - 10);
        npc->state = HumanState::Flee;
        npc->routeTimer = 0;
    }
    if (npc->health == 0)
    {
        ScheduleMonsterRespawn(*npc);
        if (npc->species == MonsterSpecies::Bee)
        {
            npc->beeDeathRemaining = HumanNPC::BeeDeathSeconds;
        }
        actor->SetActive(false);
    }
    if (npc->seasonalBoss)
    {
        RecordSeasonalBossHealth(*npc);
    }
    else if (!npc->bossMinion)
    {
        changedHumans[id] = *npc;
    }
    return true;
}

bool InfiniteWorldManager::DamageMonster(const std::string& id, int damage, SceneGraph& scene, bool interruptAttack)
{
    auto* npc = FindHuman(id);
    auto* actor = scene.Find(id);
    if (!npc || npc->role != HumanRole::Hunter || npc->health <= 0 || damage <= 0 ||
        !actor || !scene.IsActive(actor->Id()))
    {
        return false;
    }
    npc->health = std::max(0, npc->health - damage);
    npc->hitFlash = HumanNPC::HitStunSeconds / MonsterActionScale(npc->CombatGrowth());
    if (interruptAttack || npc->health == 0)
    {
        npc->attackCooldown = 0.f;
        npc->pillbug = {};
        npc->attackMonster.clear();
    }
    if (npc->health == 0)
    {
        ScheduleMonsterRespawn(*npc);
        npc->beeDeathRemaining = npc->species == MonsterSpecies::Bee ? HumanNPC::BeeDeathSeconds : 0.f;
        actor->SetActive(false);
    }
    if (npc->seasonalBoss)
    {
        RecordSeasonalBossHealth(*npc);
    }
    else if (!npc->bossMinion)
    {
        changedHumans[id] = *npc;
    }
    return npc->health == 0;
}

Vec3 InfiniteWorldManager::CollisionEscape(Vec3 from, const std::function<bool(Vec3)>& canWalk)
{
    if (canWalk(from))
    {
        return from;
    }
    constexpr float diagonal = .70710678f;
    const Vec3 directions[] = {{1, 0, 0}, {-1, 0, 0}, {0, 0, 1}, {0, 0, -1},
                                   {diagonal, 0, diagonal}, {-diagonal, 0, diagonal},
                                   {diagonal, 0, -diagonal}, {-diagonal, 0, -diagonal}};
    for (float radius = .25f; radius <= 1.25f; radius += .25f)
    {
        for (Vec3 direction : directions)
        {
            const Vec3 point = from + direction * radius;
            if (canWalk(point))
            {
                return point;
            }
        }
    }
    return from;
}

Vec3 InfiniteWorldManager::LocalDetour(Vec3 from, Vec3 goal, const std::function<bool(Vec3)>& canWalk,
                                       bool requireGoalConnection)
{
    const Vec3 delta = goal - from;
    const float distance = Distance(delta, {});
    if (distance <= .15f)
    {
        return from;
    }

    const Vec3 forward = delta * (1.f / distance);
    const Vec3 side{-forward.z, 0.f, forward.x};
    const auto clear = [&](Vec3 start, Vec3 end)
    {
        const int steps = std::max(1, static_cast<int>(std::ceil(Distance(start, end) / .2f)));
        for (int i = 0; i <= steps; ++i)
        {
            if (!canWalk(start + (end - start) * (static_cast<float>(i) / steps)))
            {
                return false;
            }
        }
        return true;
    };

    Vec3 best = from;
    float bestScore = std::numeric_limits<float>::max();
    for (float lead : {std::min(distance * .5f, 2.f), 0.f, -1.25f})
    {
        for (float offset : {1.f, -1.f, 2.f, -2.f, 3.f, -3.f})
        {
            const Vec3 point = from + forward * lead + side * offset;
            if (!clear(from, point))
            {
                continue;
            }
            if (distance <= 12.f && clear(point, goal))
            {
                return point;
            }
            if (!requireGoalConnection)
            {
                const float score = Distance(point, goal) + .2f * Distance(point, from);
                if (score < bestScore)
                {
                    best = point;
                    bestScore = score;
                }
            }
        }
    }
    return best;
}

Vec3 InfiniteWorldManager::NextStep(Vec3 from, Vec3 to, const std::function<bool(Vec3)>& canWalk)
{
    constexpr int side = 41, middle = side / 2, count = side * side;
    int gx = int(std::floor((from.x + 50) / TileSize));
    int gz = int(std::floor((from.z + 50) / TileSize));
    int tx = int(std::floor((to.x + 50) / TileSize)) - gx + middle;
    int tz = int(std::floor((to.z + 50) / TileSize)) - gz + middle;
    if (tx < 0 || tx >= side || tz < 0 || tz >= side || !canWalk(to))
        return from;
    auto center = [&](int i)
    {
        return Vec3{-48.f + (gx + i % side - middle) * TileSize,
                    0,
                    -48.f + (gz + i / side - middle) * TileSize};
    };
    const int start = count / 2, end = tz * side + tx;
    const auto clearSegment = [&](Vec3 a, Vec3 b)
    {
        const int steps = std::max(1, static_cast<int>(std::ceil(Distance(a, b) / .2f)));
        for (int i = 1; i <= steps; ++i)
        {
            if (!canWalk(a + (b - a) * (static_cast<float>(i) / steps)))
            {
                return false;
            }
        }
        return true;
    };
    if (start == end)
    {
        if (clearSegment(from, to))
        {
            return to;
        }
        return LocalDetour(from, to, canWalk, true);
    }
    std::array<int, count> previous;
    previous.fill(-1);
    previous[start] = start;
    std::queue<int> open;
    open.push(start);
    while (!open.empty() && previous[end] < 0)
    {
        int at = open.front();
        open.pop();
        Profiler::Add(PerfCounter::NavigationNodes);
        for (int next : {at - 1, at + 1, at - side, at + side})
        {
            if (next < 0 || next >= count || std::abs(next % side - at % side) > 1 || previous[next] >= 0)
            {
                continue;
            }
            const Vec3 source = at == start ? from : center(at);
            const Vec3 destination = next == end ? to : center(next);
            if (!canWalk(destination) || !clearSegment(source, destination))
            {
                continue;
            }
            previous[next] = at;
            open.push(next);
        }
    }
    if (previous[end] < 0)
        return from;
    int next = end;
    while (previous[next] != start)
        next = previous[next];
    return next == end ? to : center(next);
}
} // namespace tutorial
