#include "stdafx.h"
#include "InfiniteWorldManager.h"
#include "Profiler.h"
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

void InfiniteWorldManager::Reset(std::uint32_t value)
{
    seed = value;
    active.clear();
    changed.clear();
    previousPlayer = direction = {};
}

WorldChunk InfiniteWorldManager::Generate(ChunkCoordinate coordinate) const
{
    CpuScope scope(CpuMetric::StreamGenerate);
    WorldChunk chunk;
    chunk.coordinate = coordinate;
    float shade = float(TileHash(seed, coordinate.x, coordinate.z) % 100) / 100.f;
    chunk.groundColor = {.28f + .06f * shade, .40f + .06f * shade, .24f + .05f * shade};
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
            std::uint32_t hash = TileHash(seed, tileX, tileZ);
            // Even rows/columns form an uninterrupted walkable network across every seam.
            if (x % 2 == 0 || z % 2 == 0 || hash % 4 != 0)
                continue;
            auto kind = static_cast<BasicResourceKind>((hash / 4) % 3);
            ResourceItem item = kind == BasicResourceKind::Rock   ? ResourceItem::Stone
                                : kind == BasicResourceKind::Tree ? ResourceItem::Wood
                                                                  : ResourceItem::Banana;
            Vec3 target = center + Vec3{0, kind == BasicResourceKind::FruitTree ? 2.4f : .8f, 0};
            std::string id = chunk.id + "/resource/" + std::to_string(z * TilesPerChunk + x);
            auto saved = changed.find(id);
            chunk.resources.push_back(
                {id, kind, saved == changed.end() ? HarvestableObject(item, target) : saved->second});
        }
    Profiler::Add(PerfCounter::StreamLoaded);
    return chunk;
}

void InfiniteWorldManager::Attach(WorldChunk& chunk, SceneGraph& scene, ActorId root)
{
    if (scene.WasDestroyed(chunk.id))
        return;
    Actor& parent = scene.Ensure(chunk.id, root);
    for (auto& resource : chunk.resources)
    {
        if (scene.WasDestroyed(resource.id))
            continue;
        Actor* actor = scene.Find(resource.id);
        if (!actor)
        {
            actor = &scene.Ensure(resource.id, parent.Id());
            scene.SetWorldPosition(actor->Id(), resource.harvest.position);
            if (resource.harvest.Depleted())
                actor->SetActive(false);
            scene.SetCollider(actor->Id(), {.65f, .65f, true});
        }
        resource.harvest.position = scene.WorldPosition(actor->Id());
    }
}

void InfiniteWorldManager::Update(Vec3 player, SceneGraph& scene, ActorId root)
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
    // Bound generation work, not just the number of resident chunks.
    for (size_t i = 0; i < std::min<size_t>(2, missing.size()); ++i)
        active.emplace(missing[i], Generate(missing[i]));
    for (auto& entry : active)
        Attach(entry.second, scene, root);
    Profiler::Set(PerfCounter::StreamChunks, active.size());
    Profiler::Set(PerfCounter::StreamOverrides, changed.size());
}

bool InfiniteWorldManager::Loaded(Vec3 p) const
{
    return active.count(Coordinate(p)) != 0;
}

bool InfiniteWorldManager::CanWalk(Vec3 p) const
{
    if (!Loaded(p))
        return false;
    for (const auto& entry : active)
        for (const auto& resource : entry.second.resources)
            if (!resource.harvest.Depleted() && Distance(p, resource.harvest.position) < 1.05f)
                return false;
    return true;
}

bool InfiniteWorldManager::CanHarvest(const StreamResource& resource,
                                      Vec3 from,
                                      Vec3 head,
                                      const SceneGraph& scene) const
{
    const Actor* actor = scene.Find(resource.id);
    if (!actor || !scene.IsActive(actor->Id()) || resource.harvest.Depleted() ||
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
                                            SceneGraph& scene)
{
    for (auto& entry : active)
        for (auto& resource : entry.second.resources)
        {
            if (resource.id != id || !CanHarvest(resource, from, head, scene))
                continue;
            auto result = resource.harvest.ApplyHit(HitSource::Neck, strike, head, damage, stats, inventory);
            if (result == HarvestResult::Damaged || result == HarvestResult::Collected)
            {
                changed.erase(id);
                changed.emplace(id, resource.harvest);
                if (resource.harvest.Depleted())
                    scene.Find(id)->SetActive(false);
            }
            return result;
        }
    return HarvestResult::Miss;
}

const std::map<ChunkCoordinate, WorldChunk>& InfiniteWorldManager::Chunks() const
{
    return active;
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
