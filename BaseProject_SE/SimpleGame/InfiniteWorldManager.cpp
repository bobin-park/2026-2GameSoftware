#include "stdafx.h"
#include "TreeHarvestRewards.h"
#include "InfiniteWorldManager.h"
#include "Profiler.h"
#include "NeckActionComponent.h"
#include "GrizzlyBoss.h"
#include "AnimalNPC.h"
#include <algorithm>
#include <cmath>
#include <queue>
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
    return p.x < -50 || p.x >= 50 || p.z < -50 || p.z >= 50;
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
            if (GrizzlyBoss::Reserved(seed, center))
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
                GrizzlyBoss::Reserved(seed, center))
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
                            IsResourceTile(seed, tx, tz) || GrizzlyBoss::Reserved(seed, tile))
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
    if (lakeSnailsEnabled && countLoad)
    {
        chunk.resources.erase(std::remove_if(chunk.resources.begin(), chunk.resources.end(),
            [&](const StreamResource& resource)
            {
                if (changed.count(resource.id))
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
            if (!OutsideVillageMap(point) || GrizzlyBoss::Reserved(seed, point) ||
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
        npc.home = npc.position = npc.goal = npc.waypoint = humanSites[npc.random % humanSites.size()];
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
        const int maxHealth = MonsterHealth(npc.species);
        npc.health = saved == changedHumans.end() ? maxHealth : std::min(npc.health, maxHealth);
        npc.hitFlash = 0.f;
        npc.pillbug = {};
        npc.venom = {};
        npc.beeDeathRemaining = 0;
        npc.moving = false;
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
        if (validSite && !GrizzlyBoss::Reserved(seed, site) && Distance(site, chunk.humans.front().home) >= 6.f)
        {
            HumanNPC resident;
            resident.id = chunk.id + "/human/1";
            const auto saved = changedHumans.find(resident.id);
            if (saved != changedHumans.end())
            {
                resident = saved->second;
            }
            resident.role = HumanRole::Civilian;
            resident.home = resident.position = resident.goal = resident.waypoint = site;
            resident.random = TileHash(seed ^ 0x72d3u, coordinate.x, coordinate.z);
            chunk.humans.push_back(resident);
        }
    }
    if (countLoad)
    {
        Profiler::Add(PerfCounter::StreamLoaded);
    }
    return chunk;
}

void InfiniteWorldManager::Attach(WorldChunk& chunk, SceneGraph& scene, ActorId root)
{
    if (scene.WasDestroyed(chunk.id))
        return;
    Actor& parent = scene.Ensure(chunk.id, root);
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
            if (resource.harvest.BlocksMovement())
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

void InfiniteWorldManager::Update(Vec3 player, SceneGraph& scene, ActorId root, Season season)
{
    CpuScope scope(CpuMetric::StreamUpdate);
    if (!std::isfinite(player.x) || !std::isfinite(player.z))
        return;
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
        if (ChunkDistance(it->first, center) > 3 && !wanted.count(it->first))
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
    }
    Profiler::Set(PerfCounter::StreamChunks, active.size());
    Profiler::Set(PerfCounter::StreamOverrides, changed.size());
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
            if (resource.harvest.BlocksMovement() && Distance(p, resource.harvest.position) < 1.05f)
                return false;
    return true;
}

bool InfiniteWorldManager::CanHarvest(const StreamResource& resource,
                                      Vec3 from,
                                      Vec3 head,
                                      const SceneGraph& scene) const
{
    const Actor* actor = scene.Find(resource.id);
    if (!actor || !scene.IsActive(actor->Id()) || !resource.harvest.AvailableToHarvest() ||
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

void InfiniteWorldManager::RefreshFruit(double now)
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
            if (resource.harvest.RefreshFruit(now) || resource.harvest.RefreshNocturnal())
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

int InfiniteWorldManager::UpdateHumans(float seconds,
                                       Vec3 player,
                                       bool playerAlive,
                                       SceneGraph& scene,
                                       float vision,
                                       const std::function<void(MonsterSpecies, Vec3)>& onVenomKill,
                                       const std::function<void(MonsterSpecies, bool, Vec3)>& onAttack,
                                       const std::string& dialogueResidentId)
{
    CpuScope scope(CpuMetric::HumanAI);
    if (!std::isfinite(seconds) || seconds <= 0)
        return 0;
    const bool night = TimeWeatherManager::Instance().State().isNight;
    int damage = 0, routes = 2, count = 0, simulated = 0;
    bool playerInDanger = playerAlive && OutsideVillageMap(player);
    for (auto& chunk : active)
        for (auto& npc : chunk.second.humans)
        {
            npc.moving = false;
            npc.hitFlash = std::max(0.f, npc.hitFlash - seconds);
            if (npc.role == HumanRole::Civilian)
            {
                AnimalNPC resident;
                resident.species = chunk.second.biome == Biome::Forest ? AnimalSpecies::Bear :
                                   chunk.second.biome == Biome::Desert ? AnimalSpecies::Meerkat : AnimalSpecies::Rabbit;
                if (Actor* residentActor = scene.Find(npc.id))
                {
                    residentActor->SetActive(npc.health > 0 &&
                        (npc.id == dialogueResidentId || resident.Active(TimeWeatherManager::Instance().State())));
                }
            }
            npc.beeDeathRemaining = std::max(0.f, npc.beeDeathRemaining - seconds);
            if (npc.health > 0)
                ++count;
            Actor* actor = scene.Find(npc.id);
            if (!actor || !scene.IsActive(actor->Id()) || npc.health <= 0)
            {
                continue;
            }
            if (npc.venom.remaining > 0)
            {
                npc.health = std::max(0, npc.health - npc.venom.Tick(seconds));
                if (npc.health == 0)
                {
                    npc.beeDeathRemaining = npc.species == MonsterSpecies::Bee ? HumanNPC::BeeDeathSeconds : 0;
                    actor->SetActive(false);
                    changedHumans[npc.id] = npc;
                    if (onVenomKill)
                    {
                        onVenomKill(npc.species, npc.position);
                    }
                    continue;
                }
                changedHumans[npc.id] = npc;
            }
            if (npc.hitFlash > 0.f || npc.id == dialogueResidentId || Distance(player, npc.position) > 48)
            {
                continue;
            }
            ++simulated;
            npc.fear = std::max(0.f, npc.fear - seconds);
            npc.socialCooldown = std::max(0.f, npc.socialCooldown - seconds);
            const float previousCooldown = npc.attackCooldown;
            npc.attackCooldown = std::max(0.f, npc.attackCooldown - seconds);
            const float remainingCooldown = npc.attackCooldown;
            npc.decisionTimer -= seconds;
            npc.routeTimer -= seconds;
            bool visible = npc.role == HumanRole::Hunter && playerInDanger &&
                           Distance(player, npc.position) <= 24 &&
                           ClearHumanPath(npc.position, player, scene);
            if (npc.role == HumanRole::Hunter)
                HunterNPC::Think(npc, player, playerInDanger, visible, vision);
            else
                CivilianNPC::Think(npc, player);
            if (tutorialGuidance && chunk.second.coordinate.x == 3 && chunk.second.coordinate.z == 1)
            {
                npc.goal = npc.waypoint = npc.home;
            }
            Vec3 fromHome = npc.goal - npc.home;
            float homeDistance = Distance(fromHome, {});
            if (homeDistance > 25)
                npc.goal = npc.home + fromHome * (25.f / homeDistance);

            auto walkable = [&](Vec3 point)
            {
                return (npc.role != HumanRole::Civilian || BiomeForChunk(seed, Coordinate(point)) == chunk.second.biome) &&
                       OutsideVillageMap(point) && Loaded(point) && Distance(point, npc.home) <= 26 &&
                       !scene.Blocks(point);
            };
            if (npc.species == MonsterSpecies::Pillbug)
            {
                using Phase = PillbugAttack::Phase;
                auto& attack = npc.pillbug;
                const float elapsed = std::min(seconds, attack.remaining);
                attack.remaining -= elapsed;
                const Vec3 facing = player - npc.position;
                if (attack.phase == Phase::Ready && npc.state == HumanState::Chase && visible &&
                    Distance(facing, {}) <= PillbugAttack::ChargeRange)
                {
                    attack = {};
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
                            Distance(next, npc.home) > 26 || scene.Blocks(next, .45f))
                        {
                            attack.remaining = 0;
                            break;
                        }
                        npc.position = next;
                        attack.rollDistance += step;
                        if (playerInDanger && !attack.landedHit && Distance(next, player) <= 1.15f &&
                            ClearHumanPath(next, player, scene))
                        {
                            damage += MonsterDamageForTime(MonsterAttackDamage(npc.species), night);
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
            if (npc.routeTimer <= 0 && routes > 0)
            {
                --routes;
                Profiler::Add(PerfCounter::HumanRoutes);
                npc.routeTimer = .5f;
                if (clearRoute(npc.position, npc.goal))
                    npc.waypoint = npc.goal;
                else
                    npc.waypoint = NextStep(npc.position, npc.goal, walkable);
            }
            Vec3 delta = npc.waypoint - npc.position;
            float length = Distance(delta, {});
            bool attacking = npc.species != MonsterSpecies::Pillbug &&
                             npc.role == HumanRole::Hunter && npc.state == HumanState::Chase && visible &&
                             Distance(player, npc.position) <= 1.8f;
            const bool bee = npc.species == MonsterSpecies::Bee;
            const bool scorpion = npc.species == MonsterSpecies::Scorpion;
            const float recoveryEnd = bee ? HumanNPC::BeeRecoveryEnd : HumanNPC::ScorpionRecoveryEnd;
            const bool stingAttack = (bee || scorpion) && previousCooldown > recoveryEnd;
            if (!attacking && !stingAttack && length > .01f)
            {
                Vec3 next = npc.position + delta * (std::min(length, npc.speed * seconds) / length);
                // Check the whole segment as well as the endpoint: no boundary shortcuts.
                if (clearRoute(npc.position, next))
                {
                    npc.moving = Distance(npc.position, next) > .0001f;
                    npc.animationPhase += Distance(npc.position, next) * 4;
                    npc.position = next;
                    npc.yaw = std::atan2(delta.x, delta.z);
                    scene.SetWorldPosition(actor->Id(), next);
                    scene.SetWorldYaw(actor->Id(), npc.yaw);
                }
                else
                    npc.waypoint = npc.position;
            }
            if (attacking && remainingCooldown <= recoveryEnd)
            {
                const Vec3 facing = player - npc.position;
                if (Distance(facing, {}) > .001f)
                {
                    npc.yaw = std::atan2(facing.x, facing.z);
                    scene.SetWorldYaw(actor->Id(), npc.yaw);
                }
                npc.attackCooldown = bee ? HumanNPC::BeeWindupStart : HumanNPC::ScorpionWindupStart;
            }
            if (bee && previousCooldown > HumanNPC::BeeImpact &&
                remainingCooldown <= HumanNPC::BeeImpact && visible &&
                Distance(npc.position, player) <= 2.15f)
            {
                if (onAttack)
                {
                    onAttack(npc.species, false, npc.position);
                }
                damage += MonsterDamageForTime(MonsterAttackDamage(npc.species), night);
                Profiler::Add(PerfCounter::HumanAttacks);
            }
            if (scorpion && previousCooldown > HumanNPC::ScorpionImpact &&
                remainingCooldown <= HumanNPC::ScorpionImpact && visible)
            {
                if (onAttack)
                {
                    onAttack(npc.species, false, npc.position);
                }
                const Vec3 offset = player - npc.position;
                const float distance = Distance(player, npc.position);
                const float forward = offset.x * std::sin(npc.yaw) + offset.z * std::cos(npc.yaw);
                if (distance <= 1.8f && (distance < .3f || forward >= .65f * distance))
                {
                    damage += MonsterDamageForTime(MonsterAttackDamage(npc.species), night);
                    Profiler::Add(PerfCounter::HumanAttacks);
                }
            }
            if (changedHumans.count(npc.id))
                changedHumans[npc.id] = npc;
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
        strike == npc->lastStrike || damage <= 0 || !OutsideVillageMap(player) ||
        !NeckActionComponent::Overlaps(head, npc->position + Vec3{0, npc->HitHeight(), 0}) ||
        !ClearHumanPath(player, npc->position, scene))
        return false;
    npc->lastStrike = strike;
    npc->health = std::max(0, npc->health - damage);
    npc->hitFlash = HumanNPC::HitStunSeconds;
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
        if (npc->species == MonsterSpecies::Bee)
        {
            npc->beeDeathRemaining = HumanNPC::BeeDeathSeconds;
        }
        actor->SetActive(false);
    }
    changedHumans[id] = *npc;
    return true;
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
    if (start == end)
        return to;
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
            if (next < 0 || next >= count || std::abs(next % side - at % side) > 1 || previous[next] >= 0 ||
                !canWalk(center(next)))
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
    Vec3 waypoint = center(next);
    int steps = std::max(1, int(std::ceil(Distance(from, waypoint) / .2f)));
    for (int i = 1; i <= steps; ++i)
        if (!canWalk(from + (waypoint - from) * (float(i) / steps)))
            return center(start);
    return waypoint;
}
} // namespace tutorial
