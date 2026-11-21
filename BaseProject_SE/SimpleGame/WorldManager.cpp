#include "stdafx.h"
#include "WorldManager.h"
#include "InfiniteWorldManager.h"
#include "Profiler.h"
#include <algorithm>
#include <queue>
#include <random>
#include <stdexcept>

namespace tutorial
{
constexpr float GeneratedWorld::CellSize;
constexpr float GeneratedWorld::HalfSize;

namespace
{
bool Interior(int index)
{
    return index >= 0 && index < GeneratedWorld::CellCount && index % GeneratedWorld::Side > 0 &&
           index % GeneratedWorld::Side < GeneratedWorld::Side - 1 && index / GeneratedWorld::Side > 0 &&
           index / GeneratedWorld::Side < GeneratedWorld::Side - 1;
}

void TryAddLake(GeneratedWorld& map)
{
    constexpr int side = GeneratedWorld::Side;
    constexpr int lakeChancePercent = 65;
    std::mt19937 random(map.seed ^ 0x42a58ef1u);
    if (random() % 100 >= lakeChancePercent)
    {
        return;
    }

    // Keep the shoreline separate from the river, main trails, and settlement.
    constexpr int nearEdge = 2;
    constexpr int farEdge = side - 1 - nearEdge;
    std::array<int, 4> centers = {
        nearEdge * side + nearEdge, nearEdge * side + farEdge, farEdge * side + nearEdge, farEdge * side + farEdge};
    std::shuffle(centers.begin(), centers.end(), random);
    std::array<int, 4> corners = {-side - 1, -side + 1, side - 1, side + 1};
    std::shuffle(corners.begin(), corners.end(), random);
    const size_t cornerCount = random() % (corners.size() + 1);
    for (int center : centers)
    {
        auto cells = map.cells;
        for (int offset : {0, -1, 1, -side, side})
        {
            cells[center + offset] = 2;
        }
        for (size_t i = 0; i < cornerCount; ++i)
        {
            const int cell = center + corners[i];
            // Preserve the northwest encounter clearing at grid coordinate (3, 3).
            if (cell != 3 * side + 3)
            {
                cells[cell] = 2;
            }
        }
        auto campsite = cells;
        campsite[WorldManager::CellIndex(WorldManager::StarterFirePosition())] = 1;
        if (WorldManager::Connected(cells) && WorldManager::Connected(campsite))
        {
            map.cells = cells;
            return;
        }
    }
}

bool TryAddLakeByDistance(GeneratedWorld& map, std::mt19937& random, int minimum, int maximum)
{
    constexpr int side = GeneratedWorld::Side;
    constexpr int middle = side / 2;
    std::vector<int> centers;
    for (int z = -maximum; z <= maximum; ++z)
    {
        for (int x = -maximum; x <= maximum; ++x)
        {
            const int distanceSquared = x * x + z * z;
            if (distanceSquared >= minimum * minimum && distanceSquared <= maximum * maximum)
            {
                centers.push_back((middle + z) * side + middle + x);
            }
        }
    }
    std::shuffle(centers.begin(), centers.end(), random);
    std::array<int, 4> corners = {-side - 1, -side + 1, side - 1, side + 1};
    std::shuffle(corners.begin(), corners.end(), random);
    std::vector<int> offsets = {0, -1, 1, -side, side};
    const auto cornerCount = random() % (corners.size() + 1);
    offsets.insert(offsets.end(), corners.begin(), corners.begin() + cornerCount);
    const int fire = WorldManager::CellIndex(WorldManager::StarterFirePosition());
    for (int center : centers)
    {
        auto cells = map.cells;
        bool valid = true;
        for (int offset : offsets)
        {
            const int cell = center + offset;
            const int x = cell % side - middle;
            const int z = cell / side - middle;
            if (cells[cell] == 3 || (x <= -6 && z <= -5))
            {
                valid = false;
                break;
            }
            cells[cell] = 2;
        }
        if (!valid)
        {
            continue;
        }
        int accessibleWater = 0;
        for (int offset : offsets)
        {
            const int cell = center + offset;
            if (cells[cell - 1] == 0 || cells[cell + 1] == 0 ||
                cells[cell - side] == 0 || cells[cell + side] == 0)
            {
                ++accessibleWater;
            }
        }
        auto campsite = cells;
        campsite[fire] = 1;
        if (accessibleWater >= 2 && WorldManager::Connected(cells) && WorldManager::Connected(campsite))
        {
            map.cells = cells;
            return true;
        }
    }
    return false;
}
} // namespace

Vec3 WorldManager::CellCenter(int index)
{
    return {-GeneratedWorld::HalfSize + (index % GeneratedWorld::Side + .5f) * GeneratedWorld::CellSize,
            0,
            -GeneratedWorld::HalfSize + (index / GeneratedWorld::Side + .5f) * GeneratedWorld::CellSize};
}

int WorldManager::CellIndex(Vec3 position)
{
    if (!std::isfinite(position.x) || !std::isfinite(position.z) ||
        std::abs(position.x) >= GeneratedWorld::HalfSize || std::abs(position.z) >= GeneratedWorld::HalfSize)
        return -1;
    int x = int(std::floor((position.x + GeneratedWorld::HalfSize) / GeneratedWorld::CellSize));
    int z = int(std::floor((position.z + GeneratedWorld::HalfSize) / GeneratedWorld::CellSize));
    return z * GeneratedWorld::Side + x;
}

std::array<bool, GeneratedWorld::CellCount> WorldManager::Reachable(
    const std::array<unsigned char, GeneratedWorld::CellCount>& cells)
{
    std::array<bool, GeneratedWorld::CellCount> visited{};
    const int start = GeneratedWorld::CellCount / 2;
    if (cells[start] != 0)
        return visited;
    std::queue<int> open;
    visited[start] = true;
    open.push(start);
    while (!open.empty())
    {
        int at = open.front();
        open.pop();
        Profiler::Add(PerfCounter::GenerationNodes);
        for (int next : {at - 1, at + 1, at - GeneratedWorld::Side, at + GeneratedWorld::Side})
        {
            if (next < 0 || next >= GeneratedWorld::CellCount ||
                std::abs(next % GeneratedWorld::Side - at % GeneratedWorld::Side) > 1 || visited[next] ||
                cells[next] != 0)
                continue;
            visited[next] = true;
            open.push(next);
        }
    }
    return visited;
}

bool WorldManager::Connected(const std::array<unsigned char, GeneratedWorld::CellCount>& cells)
{
    const auto visited = Reachable(cells);
    if (!visited[GeneratedWorld::CellCount / 2])
        return false;
    for (int i = 0; i < GeneratedWorld::CellCount; ++i)
        if (cells[i] == 0 && !visited[i])
            return false;
    return true;
}

bool WorldManager::RepairConnectivity(GeneratedWorld& map)
{
    CpuScope scope(CpuMetric::ConnectivityRepair);
    // Bounded repair: every iteration connects at least one previously isolated ground cell.
    for (int pass = 0; pass < GeneratedWorld::CellCount; ++pass)
    {
        auto reachable = Reachable(map.cells);
        if (!reachable[GeneratedWorld::CellCount / 2])
            return false;
        int isolated = -1;
        for (int i = 0; i < GeneratedWorld::CellCount; ++i)
            if (map.cells[i] == 0 && !reachable[i])
            {
                isolated = i;
                break;
            }
        if (isolated < 0)
            return true;
        if (!Interior(isolated))
            return false;

        std::array<int, GeneratedWorld::CellCount> previous;
        previous.fill(-1);
        std::queue<int> open;
        open.push(isolated);
        previous[isolated] = isolated;
        int joined = -1;
        while (!open.empty() && joined < 0)
        {
            int at = open.front();
            open.pop();
            Profiler::Add(PerfCounter::GenerationNodes);
            for (int next : {at - 1, at + 1, at - GeneratedWorld::Side, at + GeneratedWorld::Side})
            {
                if (!Interior(next) || previous[next] >= 0 || map.cells[next] == 3)
                    continue;
                previous[next] = at;
                if (reachable[next])
                {
                    joined = next;
                    break;
                }
                open.push(next);
            }
        }
        if (joined < 0)
            return false; // Never demolish a house or open the map boundary.
        for (int at = joined; at != isolated; at = previous[at])
            if (map.cells[at] != 0)
            {
                map.cells[at] = 0;
                ++map.carvedCells;
                Profiler::Add(PerfCounter::GenerationCarved);
            }
    }
    return Connected(map.cells);
}

GeneratedWorld WorldManager::Generate(std::uint32_t seed, bool legacyStart, WorldTerrain terrain) const
{
    CpuScope scope(CpuMetric::WorldGenerate);
    const bool sharedBiome = !legacyStart &&
                             (terrain == WorldTerrain::SharedBiome || terrain == WorldTerrain::StreamLakes ||
                              terrain >= WorldTerrain::VariedLakes);
    const bool natural = !legacyStart && (terrain == WorldTerrain::Natural || sharedBiome);
    const bool campsiteOnly = !legacyStart && terrain == WorldTerrain::CampsiteOnly;
    // Retries are deterministic and bounded; failed candidates never enter the live scene.
    for (unsigned int attempt = 0; attempt < 8; ++attempt)
    {
        Profiler::Add(PerfCounter::GenerationAttempts);
        GeneratedWorld map;
        map.seed = seed;
        std::mt19937 random(seed + attempt * 7919u);
        const int riverRadius = 7 + int(random() % 2);
        for (int i = 0; i < GeneratedWorld::CellCount; ++i)
        {
            int x = i % GeneratedWorld::Side - GeneratedWorld::Side / 2;
            int z = i / GeneratedWorld::Side - GeneratedWorld::Side / 2;
            int radius = std::max(std::abs(x), std::abs(z));
            map.layers[i] = radius <= 5   ? WorldLayer::Village
                            : radius <= 8 ? WorldLayer::Riverside
                                          : WorldLayer::Wilderness;
            const bool mission = x <= -6 && x >= -9 && z <= -5 && z >= -9;
            if (sharedBiome)
            {
                if (!mission && InfiniteWorldManager::IsResourceTile(
                                    seed, i % GeneratedWorld::Side, i / GeneratedWorld::Side))
                {
                    map.cells[i] = 1;
                }
            }
            else if (!Interior(i))
                map.cells[i] = 1;
            else if (natural)
            {
                const bool start = z == 0 && std::abs(x) <= 1;
                const bool exitApproach = radius >= 10 && (std::abs(x) <= 1 || std::abs(z) <= 1);
                if (!start && !exitApproach && !mission && random() % 100 < (radius <= 5 ? 19 : 27))
                {
                    map.cells[i] = 1;
                }
            }
            else if (radius == riverRadius)
                map.cells[i] = 2;
            else if (radius > 5 && random() % 100 < 28)
                map.cells[i] = 1;
            // Preserve wide radial approaches and the legacy optional encounter clearing.
            if (mission)
                map.layers[i] = WorldLayer::Wilderness;
            if (!natural && Interior(i) && (std::abs(x) <= 1 || std::abs(z) <= 1 || mission))
                map.cells[i] = 0;
        }
        std::vector<Vec3> slots = {{-12, 0, -8},
                                   {12, 0, -8},
                                   {-12, 0, 8},
                                   {12, 0, 8},
                                   {-4, 0, 16},
                                   {8, 0, 16},
                                   {-16, 0, -16},
                                   {16, 0, -16}};
        if (!legacyStart)
        {
            slots.clear();
            const int houseLimit = campsiteOnly ? 10 : 5;
            const int minDistanceSquared = campsiteOnly ? 64 : 9;
            const int maxDistanceSquared = campsiteOnly ? 100 : 42;
            for (int z = -houseLimit; z <= houseLimit; ++z)
            {
                for (int x = -houseLimit; x <= houseLimit; ++x)
                {
                    const int distanceSquared = x * x + z * z;
                    if (std::abs(x) >= 2 && std::abs(z) >= 2 &&
                        distanceSquared >= minDistanceSquared && distanceSquared <= maxDistanceSquared)
                    {
                        slots.push_back({x * GeneratedWorld::CellSize, 0, z * GeneratedWorld::CellSize});
                    }
                }
            }
        }
        std::shuffle(slots.begin(), slots.end(), random);
        for (Vec3 position : slots)
        {
            const int index = CellIndex(position);
            if (!legacyStart && (map.cells[index] != 0 || std::any_of(map.houseCells.begin(),
                                                                      map.houseCells.end(),
                                                                      [&](int house)
                                                                      {
                                                                          return Distance(CellCenter(house),
                                                                                          position) < 8;
                                                                      })))
            {
                continue;
            }
            map.cells[index] = 3;
            map.houseCells.push_back(index);
            if (map.houseCells.size() == 6)
                break;
        }
        if (map.houseCells.size() != 6 || !RepairConnectivity(map) || !Connected(map.cells))
        {
            continue;
        }
        if (!legacyStart)
        {
            auto campsite = map.cells;
            campsite[CellIndex(StarterFirePosition())] = 1;
            if (!Connected(campsite))
                continue;
            if (campsiteOnly)
            {
                if (random() % 100 < 65)
                {
                    TryAddLakeByDistance(map, random, 9, 10);
                }
            }
            else if (natural && !TryAddLakeByDistance(map, random, 5, 7))
            {
                continue;
            }
            if (terrain == WorldTerrain::RingWithLakes)
            {
                TryAddLake(map);
            }
        }
        return map;
    }
    throw std::runtime_error("Unable to generate a connected world after 8 attempts");
}

const char* WorldManager::LayerName(WorldLayer value)
{
    switch (value)
    {
    case WorldLayer::Village:
        return "안전 구역 · 시작 숲";
    case WorldLayer::Riverside:
        return "강가 영역";
    case WorldLayer::Wilderness:
        return "위험 구역 · 탐험지";
    }
    return "알 수 없음";
}
} // namespace tutorial
