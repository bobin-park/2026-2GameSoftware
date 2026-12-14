#include "stdafx.h"
#include "FirstLevel.h"
#include "DayNightShadowController.h"
#include "Profiler.h"
#include "TimeWeatherManager.h"
#include "TreeHarvestRewards.h"
#include "WorldDevelopment.h"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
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
constexpr size_t BrunoResident = 1;
constexpr size_t RenResident = 8;

const char* ProfessionDialogue(WorldDevelopment::ResidentProfession profession, unsigned variant, int line)
{
    using Profession = WorldDevelopment::ResidentProfession;
    struct Topic
    {
        Profession profession;
        const char* lines[2][3];
    };
    constexpr Topic topics[] = {
        {Profession::Carpenter,
         {{"요즘 집에서 손봐야 할 곳 있어?", "마을 선반에서 목재를 가져와 흔들리는 곳부터 고치고 있어.",
           "나무는 결을 따라 다듬으면 모서리가 한결 매끈해져."},
          {"새 나무 냄새가 좋지 않아?", "오늘은 작업장 선반에 느슨한 판자가 있는지 살피려고.",
           "튼튼하게 고쳐 두면 다들 마음 놓고 쓸 수 있겠지."}}},
        {Profession::Mason,
         {{"마을길 걸어 봤어? 발에 걸리는 돌이 있으면 알려줘.", "곡괭이가 잘 들면 돌을 고르는 일도 한결 수월해.",
           "평평한 면이 위로 오게 놓으면 비 온 뒤에도 걷기 편해."},
          {"오늘은 가장자리가 고른 돌을 찾고 있어.", "돌마다 깨지는 방향이 달라. 결을 먼저 살펴봐야 해.",
           "작은 돌도 모아 두면 길의 빈틈을 메울 수 있어."}}},
        {Profession::Cook,
         {{"먹고 싶은 거 있어?", "오늘은 바나나가 맛있어. 살짝 구우면 향이 더 좋아.",
           "다 구우면 선반에 올려 둘게. 배고플 때 들러."},
          {"간식 생각났어? 나는 구운 코코넛이 좋더라.", "버섯이나 미역이 있으면 건조대에 올려 천천히 말려 둬.",
           "여럿이 나눠 먹으니 준비하는 재미가 있어."}}},
        {Profession::WanderingHunter,
         {{"이 근처에서 몬스터 본 적 있어?", "싸울 때는 달려들기 전에 상대가 어떻게 움직이는지 먼저 봐.",
           "어두워지기 전에 돌아올 길부터 확인해 둬."},
          {"오늘은 조금 먼 곳까지 걸어가 보려고.", "몬스터가 많은 곳에서는 발밑만 보지 말고 주변도 살펴.",
           "나도 위험하면 물러나. 다음에 다시 오면 되니까."}}},
        {Profession::PatrolGuard,
         {{"마을 밖에 나갔다 왔어? 수상한 건 없었어?", "주민들이 채집하는 길부터 한 바퀴 돌아보고 있어.",
           "위험한 일이 있으면 가까이 있던 주민에게 알려 줘."},
          {"잠깐 쉬었다가 마을 외곽을 다시 돌 거야.", "전투봉도 챙겨 뒀어. 위험해지면 주민들이 돌아올 시간을 벌어야지.",
           "밤에는 등불이 켜진 길로 다니면 서로 알아보기 편해."}}},
        {Profession::Blacksmith,
         {{"곡괭이 자루가 흔들리면 가져와 봐.", "공동 상자에 재료가 모이면 곡괭이나 전투봉을 만들어 선반에 올려 둬.",
           "방어 조끼도 만들어 두면 순찰 나가는 주민에게 도움이 되지."},
          {"오늘은 손에 잘 잡히는 전투봉을 만들어 보고 싶어.", "재료가 들어왔는지 보려면 마을 상자에 가 보면 돼.",
           "완성품을 올려 두면 필요한 주민이 하나씩 가져가."}}},
        {Profession::Herbalist,
         {{"오늘 밤에 돌아다닐 거야? 초원도 한번 살펴봐.", "밤꽃을 찾으면 따뜻한 차로 끓일 수 있어.",
           "버섯 같은 건 말려 두면 나중에 쓸 수 있어."},
          {"잎이 마르기 전에 향을 맡아 보면 뭐가 다른지 느껴져.", "오늘은 약초를 살피고 나서 건조대에 올린 재료도 확인하려고.",
           "바쁘게 걷다 보면 발밑의 작은 풀을 놓치기 쉽더라."}}},
        {Profession::Mayor,
         {{"마을에 들렀구나. 길은 찾기 쉬웠어?", "주민들이 모아 준 자원 덕분에 다음 공사를 준비할 수 있어.",
           "필요한 게 있으면 마을을 둘러보고 이야기해 줘."},
          {"오늘도 상자에 자원이 하나둘 들어오고 있어.", "어떤 시설을 마련할 수 있을지는 금고 앞에서 확인해 봐.",
           "잠깐 머물다 가도 좋아. 의자가 비어 있으면 쉬어 가."}}}
    };
    if (line >= 0 && line < 3)
    {
        for (const auto& topic : topics)
        {
            if (topic.profession == profession)
            {
                return topic.lines[variant % 2][line];
            }
        }
    }
    return nullptr;
}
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
#ifndef NDEBUG
    static const bool traceResidentCombat = [] {
        char setting[2]{};
        size_t length = 0;
        return getenv_s(&length, setting, sizeof(setting), "SG_RESIDENT_COMBAT_TRACE") == 0 && setting[0] == '1';
    }();
    if (traceResidentCombat &&
        (std::strcmp(category, "resident-life") == 0 || std::strcmp(category, "resident-growth") == 0))
    {
        std::fprintf(stdout, "[resident-trace] %s | %s | %s\n", time.c_str(), label.c_str(), detail.c_str());
        std::fflush(stdout);
    }
#endif
    monitorEvents.push_back({category, time + " · " + label, std::move(detail)});
}

void FirstLevel::AwardPlayerGrowth(int experience, const char* reason)
{
    const int previousLevel = stats.level;
    stats.AddExperience(experience);
    std::string detail = "+" + std::to_string(experience) + " XP · ";
    if (stats.level > previousLevel)
    {
        detail += "레벨 상승 " + std::to_string(previousLevel) + " → ";
    }
    detail += "Lv." + std::to_string(stats.level) + " · " + std::to_string(stats.experience) +
              " / " + std::to_string(stats.RequiredExperience());
    RecordMonitorEvent("player-growth", reason, std::move(detail));
}

void FirstLevel::AwardResidentGrowth(size_t index, WorldDevelopment::LifeEvent event)
{
    auto& animal = animals[index];
    const auto previousLevel = animal.growth.Level();
    const int health = animal.vitality;
    const int previousMax = ResidentMaxVitality(index);
    animal.growth.Earn(event, animal.vitality);
    animal.vitality = WorldDevelopment::AdjustResidentHealth(health, previousMax, ResidentMaxVitality(index));
    if (const char* upgrade = WorldDevelopment::ResidentEquipmentUpgrade(previousLevel, animal.growth.Level()))
    {
        RecordMonitorEvent("resident-life", residents[index].name, upgrade);
    }
    const std::string activity = event == WorldDevelopment::LifeEvent::ResourceCollected && animal.forage.target >= 0
        ? std::string(HarvestableObject::Name(resources[animal.forage.target].Item())) + " 채집"
        : WorldDevelopment::LifeEventLabel(event);
    RecordMonitorEvent("resident-growth", residents[index].name,
                       activity + " · 레벨 " +
                           std::to_string(animal.growth.Level()) + " · XP " + std::to_string(animal.growth.experience));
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

std::string FirstLevel::Settlement::Id(std::uint32_t seed) const
{
    return "settlement/" + std::to_string(seed) + "/" + std::to_string(anchor);
}

const char* FirstLevel::Settlement::Name() const
{
    switch (biome)
    {
    case Biome::Forest:
        return "숲 마을";
    case Biome::Desert:
        return "모래 마을";
    default:
        return "풀밭 마을";
    }
}

void FirstLevel::EnableSettlements(int houseCount, bool compactLayout, bool prepareArrivals,
                                  bool prepareLateArrivals, bool spacedLayout, bool harvestScenery)
{
    if (settlementsEnabled || !HasBaseCamp() || Terrain() != WorldTerrain::CampsiteOnly)
    {
        return;
    }
    CpuScope scope(CpuMetric::WorldGenerate);
    settlementsEnabled = true;
    spacedSettlementLayout = spacedLayout;
    infiniteWorld.EnableVillages(spacedLayout);
    settlementLayoutHouseCount = houseCount;
    compactSettlementLayout = compactLayout;

    std::array<int, CellCount> region{};
    std::vector<std::vector<int>> components;
    for (int cell = 0; cell < CellCount; ++cell)
    {
        if (cells[cell] != 0 || region[cell] != 0)
        {
            continue;
        }
        components.push_back({cell});
        auto& component = components.back();
        const int label = static_cast<int>(components.size());
        region[cell] = label;
        for (size_t i = 0; i < component.size(); ++i)
        {
            const int current = component[i];
            for (int next : {current - 1, current + 1, current - Side, current + Side})
            {
                if (next < 0 || next >= CellCount || region[next] != 0 || cells[next] != 0 ||
                    groundBiomes[next] != groundBiomes[cell] ||
                    Distance(CellCenter(current), CellCenter(next)) > CellSize)
                {
                    continue;
                }
                region[next] = label;
                component.push_back(next);
            }
        }
    }

    std::array<bool, CellCount> clear{};
    for (int cell = 0; cell < CellCount; ++cell)
    {
        const Vec3 point = CellCenter(cell);
        clear[cell] = cells[cell] == 0 && Distance(point, {}) >= 20.f &&
                      std::none_of(resources.begin(), resources.end(), [&](const auto& resource)
                      {
                          return Distance(point, resource.position) < 2.8f;
                      });
    }
    const auto neighbor = [](int cell, int dx, int dz)
    {
        const int x = cell % Side + dx;
        const int z = cell / Side + dz;
        return x >= 0 && x < Side && z >= 0 && z < Side ? z * Side + x : -1;
    };

    const int originalHouseCount = static_cast<int>(houses.size());
    const size_t minimumTiles = compactLayout ? WorldDevelopment::MinimumVillageTiles :
                                                WorldDevelopment::LegacyMinimumVillageTiles;
    const int villagesPerBiome = compactLayout ? 2 : 1;
    const float minimumVillageDistance = (spacedLayout ? 9.f : 6.f) * CellSize;
    std::array<int, 3> built{};
    for (int offset = 0; offset < CellCount; ++offset)
    {
        const int anchor = static_cast<int>((seed % CellCount + offset) % CellCount);
        const Biome biome = groundBiomes[anchor];
        const auto type = static_cast<size_t>(biome);
        if (built[type] >= villagesPerBiome || !clear[anchor] || region[anchor] == 0 ||
            components[region[anchor] - 1].size() < minimumTiles)
        {
            continue;
        }
        if ((compactLayout || spacedLayout) && std::any_of(settlements.begin(), settlements.end(), [&](const auto& village)
            { return Distance(village.plaza, CellCenter(anchor)) < minimumVillageDistance; }))
        {
            continue;
        }
        if (built[type] > 0)
        {
            const auto unassigned = std::count_if(animals.begin(), animals.end(), [&](const auto& animal)
            {
                Biome habitat{};
                return animal.house < originalHouseCount && animal.PreferredBiome(habitat) && habitat == biome;
            });
            if (unassigned < houseCount)
            {
                continue;
            }
        }
        const auto available = [&](int cell)
        {
            return cell >= 0 && clear[cell] && cells[cell] == 0 && region[cell] == region[anchor];
        };
        const int workshop = neighbor(anchor, -1, 0);
        const int eastPlot = neighbor(anchor, 1, 0);
        if (!available(workshop) || !available(eastPlot))
        {
            continue;
        }

        std::vector<int> plots;
        for (int dz : {-2, 2, -3, 3})
        {
            for (int dx : {-2, 0, 2})
            {
                const int house = neighbor(anchor, dx, dz);
                const int door = neighbor(anchor, dx, dz + 1);
                if (available(house) && available(door) &&
                    std::none_of(plots.begin(), plots.end(), [&](int other)
                    {
                        return Distance(CellCenter(house), CellCenter(other)) < 2.f * CellSize ||
                               (houseCount == SettlementHouseCount &&
                                (other == door || house == neighbor(other, 0, 1)));
                    }))
                {
                    plots.push_back(house);
                }
                if (static_cast<int>(plots.size()) == houseCount)
                {
                    break;
                }
            }
            if (static_cast<int>(plots.size()) == houseCount)
            {
                break;
            }
        }
        if (static_cast<int>(plots.size()) < houseCount)
        {
            continue;
        }
        for (int plot : plots)
        {
            cells[plot] = 3;
        }
        cells[anchor] = 3;
        const bool routesRemain = Connected();
        cells[anchor] = 0;
        if (!routesRemain)
        {
            for (int plot : plots)
            {
                cells[plot] = 0;
            }
            continue;
        }

        Settlement village;
        village.anchor = anchor;
        village.biome = biome;
        village.plaza = CellCenter(anchor);
        village.workshop = CellCenter(workshop);
        int minX = std::min({anchor % Side, workshop % Side, eastPlot % Side});
        int maxX = std::max({anchor % Side, workshop % Side, eastPlot % Side});
        int minZ = anchor / Side;
        int maxZ = minZ;
        for (const int plot : plots)
        {
            minX = std::min(minX, plot % Side);
            maxX = std::max(maxX, plot % Side);
            minZ = std::min(minZ, plot / Side);
            maxZ = std::max(maxZ, neighbor(plot, 0, 1) / Side);
        }
        village.footprintMinCell = minZ * Side + minX;
        village.footprintMaxCell = maxZ * Side + maxX;
        village.firstHouse = static_cast<int>(houses.size());
        village.houseCount = static_cast<int>(plots.size());
        for (int plot : plots)
        {
            const Vec3 position = CellCenter(plot);
            const int house = static_cast<int>(houses.size());
            houses.push_back({position, SettlementHouseWidth, SettlementHouseWidth, 3.2f, {.65f, .38f, .26f}});
            clear[plot] = false;
            for (size_t i = 0; i < animals.size(); ++i)
            {
                Biome habitat{};
                auto& animal = animals[i];
                if (animal.house >= originalHouseCount || !animal.PreferredBiome(habitat) || habitat != biome)
                {
                    continue;
                }
                animal.house = house;
                animal.hasHabitat = true;
                residents[i].home = residents[i].position = position + houseApproachOffset;
                residents[i].wander = true;
                if (village.mayor < 0)
                {
                    village.mayor = static_cast<int>(i);
                }
                break;
            }
        }
        clear[anchor] = clear[workshop] = clear[eastPlot] = false;
        settlements.push_back(std::move(village));
        ++built[type];
    }
    for (auto& village : settlements)
    {
        BuildSettlementProps(village);
    }
    // The original houses are generated before the villages have a footprint.
    const auto overlapsVillage = [&](Vec3 point)
    {
        constexpr float margin = CellSize + WorldDevelopment::VillageHouseBoundaryMargin;
        return std::any_of(settlements.begin(), settlements.end(), [&](const auto& village)
        {
            const Vec3 low = CellCenter(village.footprintMinCell);
            const Vec3 high = CellCenter(village.footprintMaxCell);
            return point.x >= low.x - margin && point.x <= high.x + margin &&
                   point.z >= low.z - margin && point.z <= high.z + margin;
        });
    };
    for (int i = 0; i < originalHouseCount; ++i)
    {
        auto& house = houses[i];
        const int oldCell = CellIndex(house.position);
        if (oldCell < 0 || !overlapsVillage(house.position))
        {
            continue;
        }
        std::vector<std::pair<float, int>> candidates;
        for (int cell = 0; cell < CellCount; ++cell)
        {
            const int door = neighbor(cell, 0, 1);
            const Vec3 site = CellCenter(cell);
            if (cells[cell] != 0 || door < 0 || cells[door] != 0 || overlapsVillage(site) ||
                overlapsVillage(site + houseApproachOffset) || InBaseCamp(site) ||
                std::any_of(resources.begin(), resources.end(), [&](const auto& resource)
                {
                    return resource.BlocksMovement() && Distance(resource.position, site) < 3.4f;
                }) ||
                std::any_of(houses.begin(), houses.end(), [&](const auto& other)
                {
                    return Distance(other.position + houseApproachOffset, site) < 3.4f ||
                           Distance(other.position, site + houseApproachOffset) < 3.4f;
                }))
            {
                continue;
            }
            const float biomePenalty = groundBiomes[cell] == groundBiomes[oldCell] ? 0.f : HalfSize * 4.f;
            candidates.emplace_back(Distance(site, house.position) + biomePenalty, cell);
        }
        std::sort(candidates.begin(), candidates.end());
        const auto oldValue = cells[oldCell];
        cells[oldCell] = 0;
        if (!Connected())
        {
            // An enclosed lot can remain reserved in the coarse navigation grid.
            cells[oldCell] = oldValue;
        }
        int replacement = -1;
        for (const auto& candidate : candidates)
        {
            const int cell = candidate.second;
            cells[cell] = 3;
            if (Connected())
            {
                replacement = cell;
                break;
            }
            cells[cell] = 0;
        }
        if (replacement < 0)
        {
            cells[oldCell] = oldValue;
            continue;
        }
        house.position = CellCenter(replacement);
        for (size_t resident = 0; resident < animals.size(); ++resident)
        {
            if (animals[resident].house == i)
            {
                residents[resident].home = residents[resident].position = house.position + houseApproachOffset;
                animals[resident].activityOrigin = residents[resident].home;
            }
        }
    }
    if (prepareArrivals)
    {
        PrepareSettlementArrivals();
    }
    if (prepareLateArrivals)
    {
        PrepareLateSettlementArrivals();
    }
    if (harvestScenery)
    {
        EnableSceneryHarvest();
    }
    for (const auto& village : settlements)
    {
        if (village.mayor >= 0)
        {
            animals[village.mayor].vitality = ResidentMaxVitality(village.mayor);
        }
    }
}

void FirstLevel::EnableSceneryHarvest()
{
    std::array<bool, CellCount> occupied{};
    for (const auto& resource : resources)
    {
        const int cell = CellIndex(resource.position);
        if (cell >= 0)
        {
            occupied[cell] = true;
        }
    }
    std::vector<HarvestableObject> scenery;
    for (int cell = 0; cell < CellCount; ++cell)
    {
        if (cells[cell] == 1 && !occupied[cell])
        {
            scenery.emplace_back(IsTreeObstacle(cell) ? ResourceItem::Wood : ResourceItem::Stone,
                                 ObstaclePosition(cell));
        }
    }
    // The save format validates the fixed base camp resources at the end of this list.
    const auto baseCount = HasBaseCamp() ? BaseCampResourceCount : 0;
    resources.insert(resources.end() - baseCount, scenery.begin(), scenery.end());
}

std::pair<Vec3, Vec3> FirstLevel::SettlementBounds(const Settlement& village, bool expanded) const
{
    const float padding = expanded ? CellSize : CellSize * .5f;
    const Vec3 first = CellCenter(village.footprintMinCell);
    const Vec3 last = CellCenter(village.footprintMaxCell);
    return {{std::max(-HalfSize, first.x - padding), 0.f, std::max(-HalfSize, first.z - padding)},
            {std::min(HalfSize, last.x + padding), 0.f, std::min(HalfSize, last.z + padding)}};
}

void FirstLevel::BuildSettlementProps(Settlement& village) const
{
    using Kind = Settlement::PropKind;
    const auto add = [&](Kind kind, Vec3 point, float scale, float yaw, int stage, float halfX, float halfZ)
    {
        village.props.push_back({kind, point, scale, yaw, stage, {halfX, halfZ, false}});
    };
    constexpr float step = CellSize * .5f;
    const auto bounds = SettlementBounds(village, false);
    const auto& minimum = bounds.first;
    const auto& maximum = bounds.second;
    const int columns = static_cast<int>(std::lround((maximum.x - minimum.x) / step));
    const int rows = static_cast<int>(std::lround((maximum.z - minimum.z) / step));
    std::vector<Vec3> entrances;
    const auto fenceSide = [&](Vec3 start, Vec3 along, Vec3 inward, int count, float yaw, int stage)
    {
        const int opening = (count / 4) * 2;
        const Vec3 entrance = start + along * ((opening + 1.f) * step);
        const int entranceCell = CellIndex(entrance + inward * .1f);
        if (entranceCell >= 0 && cells[entranceCell] != 2)
        {
            entrances.push_back(entrance);
        }
        for (int segment = 0; segment < count; ++segment)
        {
            if (segment == opening || segment == opening + 1)
            {
                continue;
            }
            const Vec3 point = start + along * ((segment + .5f) * step);
            const int cell = CellIndex(point + inward * .1f);
            if (cell >= 0 && cells[cell] != 2)
            {
                add(Kind::Fence, point + Vec3{0, .04f, 0}, step * .5f, yaw, stage, step * .5f, .14f);
            }
        }
    };
    const auto fencePerimeter = [&](Vec3 low, Vec3 high, int width, int depth, int stage)
    {
        fenceSide(low, {1, 0, 0}, {0, 0, 1}, width, 0, stage);
        fenceSide(high, {-1, 0, 0}, {0, 0, -1}, width, 3.14159265f, stage);
        fenceSide({low.x, 0, high.z}, {0, 0, -1}, {1, 0, 0}, depth, 1.5707963f, stage);
        fenceSide({high.x, 0, low.z}, {0, 0, 1}, {-1, 0, 0}, depth, -1.5707963f, stage);
    };
    const auto expandedBounds = SettlementBounds(village, true);
    const auto& expandedMin = expandedBounds.first;
    const auto& expandedMax = expandedBounds.second;
    const int expandedColumns = static_cast<int>(std::lround((expandedMax.x - expandedMin.x) / step));
    const int expandedRows = static_cast<int>(std::lround((expandedMax.z - expandedMin.z) / step));
    fencePerimeter(expandedMin, expandedMax, expandedColumns, expandedRows, WorldDevelopment::VillageFenceStage);

    const Vec3 plazaFire = village.PlazaFire();
    const Vec3 originalWorkshop = village.workshop;
    std::vector<Vec3> used{village.plaza, plazaFire};
    const auto pickSite = [&](Vec3 target, float clearance, Vec3 fallback, bool outerEdge = false)
    {
        Vec3 bestSite = fallback;
        float bestScore = std::numeric_limits<float>::max();
        for (int row = 0; row < rows; ++row)
        {
            for (int column = 0; column < columns; ++column)
            {
                if (outerEdge && row > 0 && row < rows - 1 && column > 0 && column < columns - 1)
                {
                    continue;
                }
                const Vec3 site = minimum + Vec3{(column + .5f) * step, 0, (row + .5f) * step};
                const int cell = CellIndex(site);
                const float score = Distance(site, target);
                if (cell < 0 || cells[cell] != 0 || score >= bestScore ||
                    std::any_of(used.begin(), used.end(), [&](Vec3 point) { return Distance(site, point) < clearance; }))
                {
                    continue;
                }
                const bool nearEntrance = std::any_of(entrances.begin(), entrances.end(), [&](Vec3 entrance)
                {
                    return Distance(site, entrance) < 2.7f;
                });
                const bool nearDoor = std::any_of(houses.begin(), houses.end(), [&](const auto& house)
                {
                    return Distance(site, house.position + houseApproachOffset) < 2.15f;
                });
                const bool nearObstacle = std::any_of(resources.begin(), resources.end(), [&](const auto& resource)
                {
                    return resource.BlocksMovement() && Distance(site, resource.position) < 1.9f;
                });
                if (!nearEntrance && !nearDoor && !nearObstacle)
                {
                    bestSite = site;
                    bestScore = score;
                }
            }
        }
        if (!outerEdge || bestScore < std::numeric_limits<float>::max())
        {
            used.push_back(bestSite);
        }
        return bestSite;
    };
    const Vec3 center = (minimum + maximum) * .5f;
    const Vec3 rim = (maximum - minimum) * .30f;
    village.workshop = pickSite(center + Vec3{-rim.x, 0, -rim.z}, 4.f, originalWorkshop);
    village.garden = pickSite(center + Vec3{rim.x, 0, -rim.z}, 4.f,
                              village.plaza + Vec3{CellSize, 0, -1.25f});
    const Vec3 shelter = pickSite(center + Vec3{0, 0, rim.z}, 3.f, plazaFire + Vec3{0, 0, 2.5f});
    constexpr float lanternScale = 1.65f;
    constexpr float lanternBaseHalfSize = .16f * lanternScale;
    const auto addSized = [&](Kind kind, Vec3 point, const FurnitureDimensions& dimensions, float yaw, int stage)
    {
        const Vec3 half = dimensions.HalfSize();
        add(kind, point, dimensions.scale, yaw, stage, half.x, half.z);
    };

    addSized(Kind::Campfire, plazaFire, SurvivalFacilitySize(FacilityKind::Campfire), 0, 1);
    addSized(Kind::RockingChair, shelter + Vec3{0, .035f, 0}, FurnitureSize(ResourceItem::RockingChair), 0, 5);
    for (const Vec3 target : {Vec3{minimum.x, 0, center.z}, Vec3{maximum.x, 0, center.z},
                              Vec3{center.x, 0, minimum.z}, Vec3{center.x, 0, maximum.z}})
    {
        const Vec3 site = pickSite(target, 3.f, center, true);
        if (Distance(site, center) > 0.f)
        {
            add(Kind::Lantern, site + Vec3{0, .07f, 0},
                lanternScale, 0, 6, lanternBaseHalfSize, lanternBaseHalfSize);
        }
    }
    addSized(Kind::DryingRack,
             pickSite(village.workshop + Vec3{3.f, 0, 0}, 2.6f, village.workshop + Vec3{2.8f, 0, 0}) +
                 Vec3{0, .08f, 0}, SurvivalFacilitySize(FacilityKind::DryingRack), 0, 2);
    addSized(Kind::Shelf,
             pickSite(village.workshop + Vec3{0, 0, -3.f}, 2.6f, village.workshop + Vec3{0, 0, -2.6f}) +
                 Vec3{0, .08f, 0}, FurnitureSize(ResourceItem::WoodenShelf), 1.5707963f, 4);
    const Vec3 garden = village.garden;
    addSized(Kind::Garden, garden, SurvivalFacilitySize(FacilityKind::Garden), 0,
             WorldDevelopment::VillageGardenStage);
    add(Kind::WaterBucket, garden + Vec3{1.65f, .04f, .40f}, .90f, 0,
        WorldDevelopment::VillageGardenStage, .38f, .33f);
    constexpr float houseHalf = 2.f;
    float nearest = std::numeric_limits<float>::max();
    Vec3 newHouse{};
    for (int row = 0; row < expandedRows; ++row)
    {
        for (int column = 0; column < expandedColumns; ++column)
        {
            const Vec3 site = expandedMin + Vec3{(column + .5f) * step, 0, (row + .5f) * step};
            const float distance = Distance(site, center);
            constexpr float edgeMargin = WorldDevelopment::VillageHouseBoundaryMargin;
            if (distance >= nearest || site.x - expandedMin.x < edgeMargin || expandedMax.x - site.x < edgeMargin ||
                site.z - expandedMin.z < edgeMargin || expandedMax.z - site.z < edgeMargin)
            {
                continue;
            }
            const auto clearGround = [&](Vec3 point)
            {
                const int cell = CellIndex(point);
                return cell >= 0 && cells[cell] == 0;
            };
            if (!clearGround(site + Vec3{-houseHalf, 0, -houseHalf}) ||
                !clearGround(site + Vec3{houseHalf, 0, -houseHalf}) ||
                !clearGround(site + Vec3{-houseHalf, 0, houseHalf}) ||
                !clearGround(site + Vec3{houseHalf, 0, houseHalf}))
            {
                continue;
            }
            const bool occupied = std::any_of(houses.begin(), houses.end(), [&](const auto& house)
            {
                return std::abs(site.x - house.position.x) < 4.2f && std::abs(site.z - house.position.z) < 4.2f;
            });
            const bool blocked = std::any_of(resources.begin(), resources.end(), [&](const auto& resource)
            {
                return resource.BlocksMovement() && Distance(site, resource.position) < 3.4f;
            });
            const bool nearFacility = Distance(site, village.plaza) < 4.f ||
                std::any_of(village.props.begin(), village.props.end(), [&](const auto& prop)
                {
                    return prop.replacedAtStage == 0 && Distance(site, prop.position) < 3.f;
                });
            if (!occupied && !blocked && !nearFacility)
            {
                newHouse = site;
                nearest = distance;
            }
        }
    }
    if (nearest < std::numeric_limits<float>::max())
    {
        add(Kind::House, newHouse, SettlementHouseRenderScale, 0,
            WorldDevelopment::VillageExpansionStage, houseHalf, houseHalf);
    }
}

void FirstLevel::PrepareSettlementArrivals()
{
    constexpr const char* arrivalNames[] = {"새 주민 1", "새 주민 2", "새 주민 3"};
    for (const auto& village : settlements)
    {
        if (village.mayor < 0)
        {
            continue;
        }
        for (int stage = 1; stage <= 3; ++stage)
        {
            const int house = village.firstHouse + stage % village.houseCount;
            AddSettlementArrival(village, house, stage, arrivalNames[stage - 1]);
        }
    }
    RefreshSettlementArrivals();
}

void FirstLevel::PrepareLateSettlementArrivals()
{
    for (const auto& village : settlements)
    {
        if (village.mayor < 0)
        {
            continue;
        }
        int stage = WorldDevelopment::VillageFunds::FirstUpgradeCycle + 1;
        for (int house = village.firstHouse; house < village.firstHouse + village.houseCount; ++house)
        {
            const bool occupied = std::any_of(animals.begin(), animals.end(), [house](const auto& animal)
            {
                return animal.house == house;
            });
            if (!occupied)
            {
                AddSettlementArrival(village, house, stage++, "이주 주민");
            }
        }
    }
    RefreshSettlementArrivals();
}

void FirstLevel::AddSettlementArrival(const Settlement& village, int house, int stage, const char* name)
{
    const auto species = village.biome == Biome::Grassland ? AnimalSpecies::Rabbit :
                         village.biome == Biome::Desert ? AnimalSpecies::Meerkat : AnimalSpecies::Bear;
    Resident resident = residents[village.mayor];
    resident.name = name;
    resident.line = "마을이 커져서 새로 이사 왔어.";
    resident.species = static_cast<int>(species);
    resident.home = houses[house].position + houseApproachOffset;
    resident.position = resident.home;
    resident.wander = true;
    residents.push_back(std::move(resident));

    AnimalNPC animal;
    animal.species = species;
    animal.house = house;
    animal.hasHabitat = false;
    animal.settlementArrivalStage = stage;
    animal.wanderSeed = seed ^ (static_cast<std::uint32_t>(animals.size() + 1) * 2654435761u);
    animal.appearance = ResidentAppearance::Variant(species, animal.wanderSeed);
    const auto peer = std::find_if(animals.begin(), animals.end(), [species](const auto& other)
    {
        return other.species == species;
    });
    if (peer != animals.end())
    {
        animal.affection = peer->affection;
        animal.rewardStage = peer->rewardStage;
    }
    animals.push_back(std::move(animal));
}

void FirstLevel::RefreshSettlementArrivals()
{
    for (size_t i = 0; i < animals.size(); ++i)
    {
        auto& animal = animals[i];
        if (animal.settlementArrivalStage == 0 || animal.hasHabitat)
        {
            continue;
        }
        const auto* village = ResidentSettlement(i);
        if (village && village->funds.fundedProjects >= animal.settlementArrivalStage)
        {
            animal.hasHabitat = true;
        }
    }
}

const FirstLevel::Settlement* FirstLevel::HouseSettlement(size_t house) const
{
    for (const auto& village : settlements)
    {
        const auto first = static_cast<size_t>(village.firstHouse);
        if (house >= first && house - first < static_cast<size_t>(village.houseCount))
        {
            return &village;
        }
    }
    return nullptr;
}

std::int64_t FirstLevel::HouseResidentLevel(size_t house) const
{
    std::int64_t level = 0;
    for (const auto& animal : animals)
    {
        if (animal.hasHabitat && !animal.visitingBase && animal.house >= 0 &&
            static_cast<size_t>(animal.house) == house)
        {
            level = std::max(level, animal.growth.Level());
        }
    }
    return level;
}

const FirstLevel::Settlement* FirstLevel::ResidentSettlement(size_t index) const
{
    const int house = animals[index].house;
    return house >= 0 ? HouseSettlement(static_cast<size_t>(house)) : nullptr;
}

WorldDevelopment::ResidentProfession FirstLevel::ResidentProfessionAt(size_t index) const
{
    const auto& animal = animals[index];
    const auto* village = ResidentSettlement(index);
    if (village && village->mayor == static_cast<int>(index))
    {
        return WorldDevelopment::ResidentProfession::Mayor;
    }
    if (!village || animal.visitingBase)
    {
        return WorldDevelopment::ProfessionForResident(animal.growth.Level(), -1);
    }
    if (animal.recruitedRank >= 0)
    {
        return WorldDevelopment::BalancedVillageProfession(animal.growth.Level(), animal.recruitedRank);
    }
    const auto priority = [&](size_t resident)
    {
        return animals[resident].house == village->firstHouse + 3 ? resident : resident + animals.size();
    };
    size_t rank = 0;
    for (size_t i = 0; i < animals.size(); ++i)
    {
        const auto& other = animals[i];
        if (static_cast<int>(i) != village->mayor && other.recruitedRank < 0 &&
            other.house >= village->firstHouse && other.house < village->firstHouse + village->houseCount &&
            priority(i) < priority(index))
        {
            ++rank;
        }
    }
    return WorldDevelopment::BalancedVillageProfession(animal.growth.Level(), rank);
}

int FirstLevel::ResidentMaxVitality(size_t index) const
{
    return WorldDevelopment::ScaleResidentStat(animals[index].MaxVitality(),
        WorldDevelopment::ProfessionStats(ResidentProfessionAt(index)).health);
}

void FirstLevel::PaySettlementIncome(size_t resident, int amount)
{
    const auto* village = ResidentSettlement(resident);
    if (!village || animals[resident].visitingBase)
    {
        return;
    }
    auto& economy = settlements[static_cast<size_t>(village - settlements.data())];
    if (economy.DepositIncome(amount))
    {
        RefreshSettlementArrivals();
        RecordMonitorEvent("settlement", village->Name(),
                           "마을 사업 " + std::to_string(economy.funds.fundedProjects) + "단계 완료");
    }
}

const VillageEconomy* FirstLevel::VillageChestContents(Vec3 player) const
{
    if (openVillageChest.empty())
    {
        return nullptr;
    }
    for (const auto& village : settlements)
    {
        if (Distance(player, village.plaza) <= 3.2f && village.Id(seed) == openVillageChest)
        {
            return &village;
        }
    }
    const auto coordinate = InfiniteWorldManager::Coordinate(player);
    const auto& chunks = infiniteWorld.Chunks();
    const auto chunk = chunks.find(coordinate);
    if (chunk != chunks.end() && !chunk->second.village.houses.empty() &&
        chunk->second.id == openVillageChest && Distance(player, chunk->second.village.center) <= 3.2f)
    {
        static const VillageEconomy empty;
        const auto* economy = infiniteWorld.VillageEconomyAt(coordinate);
        return economy ? economy : &empty;
    }
    return nullptr;
}

bool FirstLevel::InspectSettlement(Vec3 position)
{
    for (const auto& entry : infiniteWorld.Chunks())
    {
        const auto& village = entry.second.village;
        if (!village.houses.empty() && Distance(position, village.center) < 2.5f)
        {
            openVillageChest = entry.second.id;
            villageChestPage = 0;
            return true;
        }
    }
    for (const auto& village : settlements)
    {
        if (Distance(position, village.plaza) < 2.5f)
        {
            openVillageChest = village.Id(seed);
            villageChestPage = 0;
            return true;
        }
    }
    return false;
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

int FirstLevel::BaseExpansionPrice() const
{
    constexpr int prices[MaximumBaseExpansion] = {30, 80};
    return baseExpansion < MaximumBaseExpansion ? prices[baseExpansion] : 0;
}

const std::array<BaseShopItem, 6>& FirstLevel::BaseShopItems(int category)
{
    static const std::array<BaseShopItem, 6> items[] = {
        {{
            {ResourceItem::WoodTile, 8},
            {ResourceItem::MarbleTile, 12},
            {ResourceItem::StoneTile, 8},
            {ResourceItem::MosaicTile, 14},
            {ResourceItem::ShellInlayTile, 10},
            {ResourceItem::TealGlazedTile, 10},
        }},
        {{
            {ResourceItem::WoodFence, 9},
            {ResourceItem::StoneFence, 12},
            {ResourceItem::WovenFence, 9},
            {ResourceItem::WoodenGate, 19},
        }},
        {{
            {ResourceItem::Bed, 36},
            {ResourceItem::Tent, 33},
            {ResourceItem::SleepingBag, 18},
            {ResourceItem::FlowerPot, 10},
            {ResourceItem::WoodenShelf, 14},
            {ResourceItem::LowCabinet, 18},
        }},
        {{
            {ResourceItem::WoodDiningTable, 16},
            {ResourceItem::MarbleDiningTable, 14},
            {ResourceItem::PearlDiningTable, 14},
            {ResourceItem::WoodenChair, 11},
        }},
        {{
            {ResourceItem::SingleSofa, 17},
            {ResourceItem::DoubleSofa, 27},
            {ResourceItem::RockingChair, 16},
            {ResourceItem::TeaTable, 12},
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
           humanInteractionTarget.empty() && !openStorage && openVillageChest.empty() && !intro.speaking &&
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
    boomerang = {};
    coconutBomb = {};
    bombFlash = 0.f;
    if (!leavingBase)
    {
        infiniteWorld.Suspend(world.scene);
    }
    seat = {};
    giftExchange = {};
    residentTrade = {};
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
        Notify("첫 탐사를 마쳤습니다. 탐사지역에서 활동 중인 주민과 대화해 보세요.");
    }
    else if (leavingBase && baseTutorial.stage == BaseTutorialStage::NightExploration)
    {
        Notify(inventory.HasTailLight() ? "횃불로 주변을 밝히세요. 밤에는 몬스터의 공격이 더 강해집니다."
                                        : "횃불을 장착하세요. 밤에는 몬스터의 공격이 더 강해집니다.");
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
    if (std::any_of(settlements.begin(), settlements.end(), [&](const Settlement& village)
        {
            return std::abs(p.x - village.plaza.x) < 1.3f && std::abs(p.z - village.plaza.z) < 1.05f;
        }))
    {
        return false;
    }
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
                                    return resource.ReplacesScenery() && CellIndex(resource.position) == cell;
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
    settlements.clear();
    settlementsEnabled = false;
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
    openVillageChest.clear();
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
    rewardedStreamConversations.clear();
    streamConversationDay = 0;
    conversationGestureRemaining = 0.f;
    giftExchange = {};
    residentTrade = {};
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
        for (int pass = 0; pass < 3; ++pass)
        {
            for (size_t i = 0; i < animals.size(); ++i)
            {
                auto& animal = animals[i];
                Biome biome{};
                if (animal.hasHabitat || !animal.PreferredBiome(biome))
                {
                    continue;
                }
                if (pass == 2 && animal.species != AnimalSpecies::Rabbit)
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
                            const float spacing = pass == 2 ? 2.f * CellSize : animals[other].species == animal.species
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
    if (std::any_of(settlements.begin(), settlements.end(), [&](const Settlement& village)
        {
            return Distance(position, village.plaza) < 2.f ||
                   Distance(position, village.workshop) < 2.f;
        }))
    {
        return PlacementFailure::Facility;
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
    if (item == ResourceItem::Antidote)
    {
        if (playerVenom.remaining <= 0.f)
        {
            Notify("중독 상태가 아닙니다.");
        }
        else if (inventory.RemoveSelected())
        {
            playerVenom = {};
            consumedItem = item;
            consumeVisual = ConsumeSeconds;
            Notify("독 해독제를 사용해 중독을 해제했습니다.");
        }
        return true;
    }
    const float freshness = inventory.Freshness(inventory.SelectedIndex());
    const auto nutrition = ItemNutrition(item, freshness);
    if (nutrition.fullness <= 0)
    {
        return false;
    }
    CpuScope scope(CpuMetric::Interaction);
    const ResourceItem meal = baseTutorial.fruitChoice == 1 ? ResourceItem::RoastedBanana
                                                           : ResourceItem::RoastedCoconut;
    const ResourceItem rawFruit = baseTutorial.fruitChoice == 1 ? ResourceItem::Banana : ResourceItem::Coconut;
    if (baseTutorial.stage == BaseTutorialStage::Meal && !baseTutorial.roasted && item == rawFruit &&
        inventory.Count(item) == 1)
    {
        Notify("첫 끼니에 쓸 과일입니다. 모닥불 앞에서 Shift+R로 구우세요.");
        return true;
    }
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
                    AwardPlayerGrowth(10, "텃밭 수확");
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
        ShareResidentRelationship(issuer);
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

bool FirstLevel::TryStartResidentTrade(World& world, int slot, Vec3 cursor)
{
    CpuScope scope(CpuMetric::Interaction);
    const auto picked = world.PickClickTarget(cursor, true, true);
    if (picked.name.empty())
    {
        return false;
    }

    const auto offered = inventory.At(slot);
    int target = -1;
    AnimalSpecies species = AnimalSpecies::Rabbit;
    const auto* streamed = infiniteWorld.FindHuman(picked.name);
    if (streamed)
    {
        species = StreamResidentSpecies(InfiniteWorldManager::BiomeForChunk(
            seed, InfiniteWorldManager::Coordinate(streamed->home)));
    }
    else
    {
        for (size_t i = 0; i < residents.size(); ++i)
        {
            if (picked.name == "resident/" + std::to_string(i))
            {
                target = static_cast<int>(i);
                species = animals[i].species;
                break;
            }
        }
    }
    if (intro.Active() && (intro.stage != 5 || intro.resident != target || offered.item != ResourceItem::Wood))
    {
        Notify("관계 배우기 단계에서 대화한 주민에게 목재 1개를 드래그하세요.");
        return true;
    }
    if (Distance(world.player, picked.position) >= 2.5f || !ClearSegment(world.player, picked.position))
    {
        Notify("거래하려면 주민에게 가까이 다가가세요.");
        return true;
    }

    residentTrade = {picked.name, target, slot, offered, ResidentPremiumItem(species)};
    world.giraffe.Cancel();
    world.neckAction.Reset();
    return true;
}

void FirstLevel::HandleResidentTrade(World& world, Input& input)
{
    const auto* actor = world.scene.Find(residentTrade.actor);
    const auto& current = inventory.At(residentTrade.slot);
    const auto& offered = residentTrade.offered;
    const Vec3 position = actor ? world.scene.WorldPosition(actor->Id()) : Vec3{};
    if (!actor || !world.scene.IsVisible(actor->Id()) || !world.ActorActive(residentTrade.actor) ||
        Distance(world.player, position) >= 2.5f || !ClearSegment(world.player, position) ||
        current.item != offered.item || current.count != offered.count ||
        current.durability != offered.durability || current.freshUntil != offered.freshUntil)
    {
        residentTrade = {};
        Notify("거래가 취소되었습니다.");
    }
    else if (input.pressed[27])
    {
        residentTrade = {};
    }
    else if (input.pressed['1'] || input.pressed['2'])
    {
        const auto trade = residentTrade;
        if (input.pressed['1'])
        {
            if (intro.Active())
            {
                Notify("이 단계에서는 2를 눌러 선물하세요.");
            }
            else if (trade.Price() <= 0)
            {
                residentTrade = {};
                Notify("이 물품은 판매할 수 없습니다.");
            }
            else
            {
                residentTrade = {};
                if (WorldDevelopment::SellOne(inventory, trade.slot, stats.gold, trade.premium))
                {
                    itemMadeSoundPending = true;
                    const auto detail = std::string(HarvestableObject::Name(trade.offered.item)) +
                                        " 1개 판매 · +" + std::to_string(trade.Price()) + "코인";
                    RecordMonitorEvent("resident-event",
                                       trade.resident >= 0 ? residents[trade.resident].name : "탐사지역 주민", detail);
                    Notify(detail);
                }
                else
                {
                    Notify("코인 보유 한도 또는 가방 상태를 확인하세요.");
                }
            }
        }
        else
        {
            residentTrade = {};
            if (trade.resident >= 0)
            {
                GiveResidentTradeGift(world, trade.resident, trade.slot);
            }
            else
            {
                const int peer = StreamResidentRelationship(trade.actor);
                const auto* visitor = infiniteWorld.FindHuman(trade.actor);
                int gain = 0;
                bool disliked = false;
                if (peer >= 0 && visitor && visitor->fear <= 0.f &&
                    animals[peer].Give(inventory, trade.slot, stats, TimeWeatherManager::Instance().State(),
                                       false, gain, disliked))
                {
                    ShareResidentRelationship(peer);
                    Notify("선물 전달 · 호감도 " + std::string(gain > 0 ? "+" : "") + std::to_string(gain));
                }
                else
                {
                    Notify("지금은 이 아이템을 선물할 수 없습니다.");
                }
            }
        }
    }
    input.Clear();
}

void FirstLevel::GiveResidentTradeGift(World& world, int target, int slot)
{
    auto& animal = animals[target];
    const auto gift = inventory.At(slot).item;
    int gain = 0;
    bool disliked = false;
    if (!animal.Give(inventory, slot, stats, TimeWeatherManager::Instance().State(), intro.Active(), gain, disliked))
    {
        Notify(animal.affection >= 100 ? "이미 최대 호감도입니다." : "지금은 이 아이템을 선물할 수 없습니다.");
        return;
    }
    ShareResidentRelationship(static_cast<size_t>(target));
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
        return;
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
    return;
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

    const auto localRoute = [&]()
    {
        const Vec3 detour = InfiniteWorldManager::LocalDetour(
            from, destination, [&](Vec3 point) { return CanWalk(point); }, true);
        return Distance(from, detour) > .15f ? std::vector<Vec3>{destination, detour} : std::vector<Vec3>{};
    };
    const int start = CellIndex(from);
    const int finish = CellIndex(destination);
    if (start < 0 || finish < 0 || !ClearSegment(from, CellCenter(start)) ||
        !ClearSegment(CellCenter(finish), destination))
    {
        return localRoute();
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
        return localRoute();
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

bool FirstLevel::MoveResidentStep(size_t index, Vec3 destination, float speed, float dt)
{
    auto& animal = animals[index];
    auto& position = residents[index].position;
    if (animal.detouring && (Distance(destination, animal.movementDetourGoal) > 1.25f ||
                             Distance(position, animal.movementDetour) <= .06f))
    {
        animal.detouring = false;
    }
    const Vec3 moveTarget = animal.detouring ? animal.movementDetour : destination;
    const Vec3 offset = moveTarget - position;
    const float distance = Distance(offset, {});
    if (distance <= .06f)
    {
        return true;
    }
    const bool alreadyAttempted = animal.movementAttempted;
    animal.movementAttempted = true;
    const float moveScale = WorldDevelopment::ProfessionStats(ResidentProfessionAt(index)).moveSpeed / 100.f;
    const float stride = std::min(distance, speed * moveScale * dt);
    const Vec3 next = position + offset * (stride / distance);
    if (stride <= 0.f || !ClearSegment(position, next))
    {
        animal.detouring = false;
        animal.moveStall += alreadyAttempted ? 0.f : dt;
        if (animal.moveStall >= InfiniteWorldManager::MovementStallSeconds && residentRecoveryRoutes > 0)
        {
            --residentRecoveryRoutes;
            Profiler::Add(PerfCounter::HumanRoutes);
            animal.moveStall = 0.f;
            const auto canWalk = [&](Vec3 point) { return CanWalk(point); };
            if (!canWalk(position))
            {
                position = InfiniteWorldManager::CollisionEscape(position, canWalk);
            }
            Vec3 waypoint = InfiniteWorldManager::NextStep(position, destination, canWalk);
            if (Distance(waypoint, position) <= .15f)
            {
                waypoint = InfiniteWorldManager::LocalDetour(position, destination, canWalk);
            }
            animal.detouring = Distance(waypoint, position) > .15f;
            animal.movementDetour = waypoint;
            animal.movementDetourGoal = destination;
        }
        return false;
    }
    animal.moveStall = 0.f;
    position = next;
    animal.heading = std::atan2(offset.x, offset.z);
    animal.walking = true;
    animal.running = speed > 2.f;
    animal.walkPhase = std::fmod(animal.walkPhase + stride * 4.8f, 6.2831853f);
    return stride >= distance && !animal.detouring;
}

void FirstLevel::FinishResidentEncounter(size_t index, bool playerHelped)
{
    auto& animal = animals[index];
    animal.encounter = ResidentEncounter::None;
    animal.assistingResident = false;
    animal.threatId.clear();
    animal.lastEncounterDay = static_cast<int>(TimeWeatherManager::Instance().State().dayOfYear);
    animal.playerHelped = playerHelped;
    RecordMonitorEvent("resident-life", residents[index].name,
                       playerHelped ? "플레이어 도움으로 위기 종료 · 일과 복귀" : "위기 종료 · 일과 복귀");
}

void FirstLevel::CallResidentForHelp(World& world, size_t index, const HumanNPC& attacker)
{
    constexpr float helpRadius = 12.f;
    constexpr size_t maxHelpers = 2;
    const auto& victim = animals[index];
    if (victim.visitingBase || victim.assistingResident)
    {
        return;
    }

    size_t assigned = 0;
    const auto* victimVillage = ResidentSettlement(index);
    std::vector<std::pair<float, size_t>> candidates;
    for (size_t i = 0; i < animals.size(); ++i)
    {
        const auto& ally = animals[i];
        const bool villageGuard = victimVillage && ResidentSettlement(i) == victimVillage &&
            ResidentProfessionAt(i) == WorldDevelopment::ResidentProfession::PatrolGuard;
        if (i == index || (ally.species != victim.species && !villageGuard))
        {
            continue;
        }
        if (ally.assistingResident && ally.threatId == attacker.id)
        {
            ++assigned;
            continue;
        }
        if (ally.encounter != ResidentEncounter::None || ally.villageDefense.retreating ||
            ally.schedule != ResidentSchedule::Outdoors ||
            ally.visitingBase || ally.vitality <= 0 || static_cast<int>(i) == dialogueResident)
        {
            continue;
        }

        const auto position = residents[i].position;
        const float distance = Distance(residents[index].position, position);
        if (distance > helpRadius || Distance(position, attacker.position) > helpRadius + 4.f ||
            Distance(position, world.player) > 38.f)
        {
            continue;
        }
        const auto id = "resident/" + std::to_string(i);
        if (world.scene.Find(id) && world.ActorActive(id) && ClearSegment(position, attacker.position))
        {
            candidates.emplace_back(distance, i);
        }
    }

    std::sort(candidates.begin(), candidates.end());
    for (const auto& candidate : candidates)
    {
        if (assigned >= maxHelpers)
        {
            break;
        }
        auto& ally = animals[candidate.second];
        ally.encounter = ResidentEncounter::Defending;
        ally.assistingResident = true;
        ally.threatId = attacker.id;
        ally.playerHelped = false;
        ally.strikeTimer = 0.f;
        RecordMonitorEvent("resident-life", residents[candidate.second].name, ally.EncounterActivity());
        ++assigned;
    }
}

bool FirstLevel::InsideResidentVillage(size_t index, Vec3 position) const
{
    const auto* village = ResidentSettlement(index);
    if (!village)
    {
        return false;
    }
    const Vec3 low = CellCenter(village->footprintMinCell);
    const Vec3 high = CellCenter(village->footprintMaxCell);
    const float margin = CellSize * (village->funds.fundedProjects >= WorldDevelopment::VillageExpansionStage
                                      ? 1.5f : .5f);
    return position.x >= low.x - margin && position.x <= high.x + margin &&
           position.z >= low.z - margin && position.z <= high.z + margin;
}

bool FirstLevel::HitResident(World& world, size_t index, int damage, const HumanNPC& attacker)
{
    auto& animal = animals[index];
    if (animal.vitality <= 0 || animal.encounter == ResidentEncounter::Recovering ||
        animal.schedule != ResidentSchedule::Outdoors || animal.visitingBase)
    {
        return false;
    }
    const auto* village = ResidentSettlement(index);
    if (animal.villageDefense.Withdrawing(world.elapsed) ||
        (village && village->mayor >= 0 && animal.villageDefense.retreating &&
         Distance(residents[index].position, residents[village->mayor].home) <= WorldDevelopment::VillageRefugeRadius))
    {
        return false;
    }
    if (InsideResidentVillage(index, residents[index].position))
    {
        if (!animal.villageDefense.Allows(attacker.id, world.elapsed))
        {
            return false;
        }
        animal.villageDefense.Claim(attacker.id, world.elapsed);
    }
    if (animal.threatId != attacker.id || animal.encounter != ResidentEncounter::Defending)
    {
        const bool wasForaging = animal.forage.target >= 0;
        animal.threatId = attacker.id;
        animal.playerHelped = false;
        animal.encounter = ResidentEncounter::Defending;
        RecordMonitorEvent("resident-life", residents[index].name,
                           std::string(wasForaging ? "채집 중 몬스터에게 피격 · " : "몬스터에게 피격 · ") +
                               attacker.id);
    }
    const auto profession = ResidentProfessionAt(index);
    const int armor = WorldDevelopment::ScaleResidentDefense(
        WorldDevelopment::ResidentArmorBonus(animal.hasVillageArmor), profession);
    if (profession != WorldDevelopment::ResidentProfession::Mayor)
    {
        animal.vitality = std::max(0, animal.vitality - std::max(1, damage - armor));
    }
    animal.hitVisual = .25f;
    if (village)
    {
        animal.villageDefense.UpdateRetreat(animal.vitality, ResidentMaxVitality(index), world.elapsed);
    }
    CallResidentForHelp(world, index, attacker);
    if (animal.vitality > 0)
    {
        return false;
    }
    animal.assistingResident = false;
    if (baseTutorial.stage == BaseTutorialStage::Complete && !animal.visitingBase)
    {
        animal.successorAt = world.elapsed + 2. * TimeWeatherManager::Instance().Settings().secondsPerDay;
        animal.schedule = ResidentSchedule::Indoors;
        animal.encounter = ResidentEncounter::None;
        animal.threatId.clear();
        animal.returnRoute.clear();
        animal.dailyRoute.clear();
        if (auto* actor = world.scene.Find("resident/" + std::to_string(index)))
        {
            actor->SetActive(false);
        }
        RecordMonitorEvent("resident-life", residents[index].name, "몬스터에게 사망 · 후임 주민 대기");
        return true;
    }
    animal.encounter = ResidentEncounter::Recovering;
    animal.recoveryUntil = world.elapsed + 16.;
    animal.lastEncounterDay = static_cast<int>(TimeWeatherManager::Instance().State().dayOfYear);
    animal.threatId.clear();
    animal.dailyRoute.clear();
    animal.dailyArrived = false;
    RecordMonitorEvent("resident-life", residents[index].name, "피격 후 후퇴 · 회복 시작");
    return false;
}

bool FirstLevel::UpdateResidentEncounter(World& world, size_t index, float dt)
{
    auto& animal = animals[index];
    auto& resident = residents[index];
    if (animal.encounter == ResidentEncounter::Recovering)
    {
        if (world.elapsed < animal.recoveryUntil)
        {
            MoveResidentStep(index, resident.home, 3.f, dt);
            return true;
        }
        animal.vitality = ResidentMaxVitality(index);
        FinishResidentEncounter(index, animal.playerHelped);
        return false;
    }
    if (Distance(world.player, resident.position) > 38.f)
    {
        if (!animal.threatId.empty())
        {
            FinishResidentEncounter(index, animal.playerHelped);
        }
        return false;
    }
    constexpr float pursuitRange = 16.f;
    auto* threat = animal.threatId.empty() ? nullptr : infiniteWorld.FindHuman(animal.threatId);
    if (!animal.threatId.empty() && (!threat || threat->health <= 0 ||
        !world.ActorActive(animal.threatId) || Distance(threat->position, resident.position) > pursuitRange))
    {
        FinishResidentEncounter(index, animal.playerHelped);
        return false;
    }
    if (!threat)
    {
        animal.huntSearchWait = std::max(0.f, animal.huntSearchWait - dt);
        if (animal.huntSearchWait > 0.f || animal.visitingBase || animal.shelter != ResidentShelter::None ||
            baseTutorial.Active() ||
            ResidentProfessionAt(index) != WorldDevelopment::ResidentProfession::WanderingHunter)
        {
            return false;
        }
        animal.huntSearchWait = 1.f;
        threat = infiniteWorld.NearestHuntTarget(resident.position, world.scene);
        if (!threat)
        {
            return false;
        }
        animal.threatId = threat->id;
        animal.playerHelped = false;
        animal.encounter = ResidentEncounter::Defending;
        RecordMonitorEvent("resident-life", resident.name, "떠돌이 사냥꾼 · 몬스터 추적 시작 · " + threat->id);
    }

    if (animal.forage.target >= 0)
    {
        animal.forage.Cancel();
        animal.dailyRoute.clear();
    }
    const Vec3 offset = threat->position - resident.position;
    const float distance = Distance(offset, {});
    if (animal.encounter == ResidentEncounter::Defending)
    {
        if (distance > ResidentStrikeReach || !ClearSegment(resident.position, threat->position))
        {
            MoveResidentStep(index, threat->position, animal.assistingResident ? 3.6f : 2.3f, dt);
        }
        else if (animal.strikeTimer <= 0.f)
        {
            animal.heading = std::atan2(offset.x, offset.z);
            const auto profession = ResidentProfessionAt(index);
            animal.strikeTimer = ResidentStrikeInterval(animal.growth.Level(), profession);
            const auto* village = ResidentSettlement(index);
            const int equipment = village && village->funds.fundedProjects >= 3 ? 4 : 0;
            const int before = threat->health;
            const int weapon = ResidentProfessionAt(index) == WorldDevelopment::ResidentProfession::Mayor
                                   ? WorldDevelopment::MayorAttackBonus
                                   : WorldDevelopment::ResidentWeaponBonus(animal.growth.Level());
            const bool defeated = infiniteWorld.DamageMonster(
                animal.threatId, WorldDevelopment::ScaleResidentStat(
                    8 + animal.growth.AttackBonus() + equipment + weapon + (animal.hasVillageWeapon ? 6 : 0),
                    WorldDevelopment::ProfessionStats(profession).monsterDamage), world.scene);
            if (threat->health < before)
            {
                RecordMonitorEvent("resident-life", resident.name, "반격 명중 · " + threat->id);
            }
            if (defeated)
            {
                AwardResidentGrowth(index, WorldDevelopment::LifeEvent::OpponentDefeated);
                DropMonsterReward(*threat);
                FinishResidentEncounter(index, animal.playerHelped);
            }
        }
    }
    else if (distance > .001f)
    {
        const Vec3 away = offset * (-2.f / distance);
        for (const Vec3 direction : {away, Vec3{-away.z, 0, away.x}, Vec3{away.z, 0, -away.x}})
        {
            MoveResidentStep(index, resident.position + direction, 3.6f, dt);
            if (animal.walking)
            {
                break;
            }
        }
    }
    return true;
}

const char* FirstLevel::ResidentDailyActivity(size_t index) const
{
    // This order follows the stable resident roster used by save records.
    constexpr const char* jobs[][2] = {
        {"방문객 맞이 준비", "초원 길 안내"}, {"등불 손질", "숲길 순찰"},
        {"꽃이 핀 자리 돌보기", "이웃과 꽃 교환"}, {"아침 제빵", "이웃에게 빵 나누기"},
        {"목재 손질", "집 주변 수리할 곳 찾기"}, {"우편 정리", "밤 우편 배달"},
        {"꽃다발 준비", "꽃을 받을 이웃 방문"}, {"낚시 자리 살피기", "물가 순찰"},
        {"밤길과 등불 살피기", "새벽 관찰 기록"}, {"집 앞 정리", "이웃 방문"},
        {"벌이 모인 꽃 살피기", "초원 꽃길 둘러보기"}, {"숲길 돌보기", "숲 순찰"},
        {"오아시스 작물 돌보기", "수확한 작물 나누기"}, {"그릇 빚기", "밤 작업 기록"},
        {"나룻길 살피기", "초원 길 안내"}, {"옷감 손질", "수선품 전달"},
        {"악기 손질", "이웃에게 연주 들려주기"}, {"도구 정리", "수리할 곳 돌아보기"},
        {"요리 재료 준비", "이웃과 음식 나누기"}, {"관측 도구 손질", "숲 가장자리 관찰"}
    };
    const auto& animal = animals[index];
    if (animal.forage.progress > 0.f)
    {
        return "채집 중";
    }
    if (animal.forage.target >= 0)
    {
        return "채집물로 이동 중";
    }
    const auto profession = ResidentProfessionAt(index);
    if (profession != WorldDevelopment::ResidentProfession::None)
    {
        return WorldDevelopment::ProfessionName(profession);
    }
    if (index < sizeof(jobs) / sizeof(jobs[0]) &&
        (animal.dailyPhase == ResidentDailyPhase::Work || animal.dailyPhase == ResidentDailyPhase::Errand))
    {
        return jobs[index][animal.dailyPhase == ResidentDailyPhase::Errand ? 1 : 0];
    }
    return animal.DailyActivity();
}

bool FirstLevel::ResidentLantern(Vec3& position) const
{
    const auto& weather = TimeWeatherManager::Instance().State();
    if (Terrain() != WorldTerrain::CampsiteOnly || !weather.isNight || animals.size() <= BrunoResident ||
        !animals[BrunoResident].hasHabitat)
    {
        return false;
    }
    const int days = static_cast<int>(TimeWeatherManager::Instance().Settings().daysPerSeason * 4);
    const int day = static_cast<int>(weather.dayOfYear);
    const int workDay = weather.hour < weather.sunrise ? (day + days - 1) % days : day;
    if (animals[BrunoResident].lastWorkDay != workDay)
    {
        return false;
    }
    position = residents[BrunoResident].home;
    return true;
}

bool FirstLevel::UpdateResidentForage(World& world, size_t index, int activityDay, float dt, bool& routeUsed)
{
    auto& animal = animals[index];
    auto& resident = residents[index];
    auto& forage = animal.forage;
    const auto profession = ResidentProfessionAt(index);
    const auto* village = ResidentSettlement(index);
    const bool explorer = village && WorldDevelopment::ExploresForVillage(profession);
    const float homeRange = explorer ? 44.f : village ? 18.f : 30.f;
    if (animal.carriedSupply != ResourceItem::Count)
    {
        return false;
    }
    Vec3 droppedPoint;
    ResourceItem dropped = ResourceItem::Count;
    if (ResidentSettlement(index) && ResidentDroppedSupply(world, resident.position, resident.home, droppedPoint, dropped))
    {
        forage.Cancel();
        animal.dailyRoute.clear();
        if (dropped != ResourceItem::Count)
        {
            animal.carriedSupply = dropped;
            animal.cargo = ResidentCargo::Gathered;
            forage.Finish(dropped, false);
            AwardResidentGrowth(index, WorldDevelopment::LifeEvent::ResourceCollected);
        }
        else
        {
            MoveResidentStep(index, droppedPoint, 1.9f, dt);
        }
        return true;
    }
    const auto canGather = [&](const HarvestableObject& resource)
    {
        return resource.AvailableForLifeForage(true) &&
               WorldDevelopment::ResidentCanGather(resource.Item(), animal.growth.Level(),
                                                  animal.hasVillageAxe, animal.hasVillagePickaxe);
    };
    if (forage.target >= 0 && !canGather(resources[forage.target]))
    {
        forage.Cancel();
        animal.dailyRoute.clear();
    }
    if (forage.target < 0)
    {
        if (forage.collected > 1.f)
        {
            return true;
        }
        if (forage.wait > 0.f || routeUsed)
        {
            return false;
        }
        forage.wait = 1.f;
        float best = std::numeric_limits<float>::max();
        for (size_t i = 0; i < resources.size(); ++i)
        {
            const auto& resource = resources[i];
            const Vec3 ground{resource.position.x, 0, resource.position.z};
            const auto distance = Distance(resident.position, ground);
            // All reachable preferred resources within the search radius rank ahead of ordinary ones.
            const bool tradeResource =
                (profession == WorldDevelopment::ResidentProfession::Carpenter && animal.hasVillageAxe &&
                 resource.Item() == ResourceItem::Wood) ||
                (profession == WorldDevelopment::ResidentProfession::Mason && animal.hasVillagePickaxe &&
                 resource.Item() == ResourceItem::Stone);
            const float preference = tradeResource ? -60.f :
                WorldDevelopment::ProfessionPrefers(profession, resource.Item()) ? 0.f : 40.f;
            if (distance >= homeRange || distance + preference >= best || !canGather(resource) ||
                (forage.blockedTime > 0.f && forage.blockedTarget == static_cast<int>(i)) ||
                Distance(resident.home, ground) > homeRange || InBaseCamp(ground))
            {
                continue;
            }
            const float angle = std::atan2(resident.position.x - ground.x, resident.position.z - ground.z);
            for (const float turn : {0.f, .9f, -.9f, 2.1f, -2.1f, 3.14159f})
            {
                const Vec3 direction{std::sin(angle + turn), 0, std::cos(angle + turn)};
                const bool needsTool = resource.Item() == ResourceItem::Wood || resource.Item() == ResourceItem::Stone;
                const Vec3 point = ground + direction * (resource.Aquatic() ? 2.85f : needsTool ? 2.5f : 1.45f);
                const bool direct = ClearSegment(resident.position, point);
                const int approachCell = CellIndex(point);
                if (CanWalk(point) && (direct || (approachCell >= 0 &&
                    ClearSegment(CellCenter(approachCell), point))))
                {
                    const float score = distance + preference + (direct ? 0.f : 5.f);
                    if (score < best)
                    {
                        best = score;
                        forage.target = static_cast<int>(i);
                        forage.approach = point;
                    }
                    break;
                }
            }
        }
        if (forage.target < 0)
        {
            return false;
        }
        routeUsed = true;
        animal.dailyRoute = ResidentRoute(resident.position, forage.approach);
        animal.dailyArrived = false;
        if (animal.dailyRoute.empty())
        {
            forage.SkipBlockedTarget();
            return false;
        }
    }

    if (!animal.dailyRoute.empty())
    {
        if (MoveResidentStep(index, animal.dailyRoute.back(), 1.9f, dt))
        {
            animal.dailyRoute.pop_back();
        }
        else if (dt > 0.f && !animal.walking && !animal.MovementRecoveryPending())
        {
            forage.SkipBlockedTarget();
            animal.dailyRoute.clear();
        }
        return true;
    }
    if (Distance(resident.position, forage.approach) > .25f)
    {
        forage.Cancel();
        return false;
    }

    auto& source = resources[forage.target];
    const auto direction = source.position - resident.position;
    animal.heading = std::atan2(direction.x, direction.z);
    const bool usingTool = (source.Item() == ResourceItem::Stone && animal.hasVillagePickaxe) ||
                           (source.Item() == ResourceItem::Wood && animal.hasVillageAxe);
    forage.progress += dt * (usingTool ? 1.5f : 1.f) * WorldDevelopment::ResidentGatherSpeed(profession, source.Item());
    if (forage.progress >= LifeForage::GatherSeconds && source.TakeLifeForage(world.elapsed, true))
    {
        const auto previousLevel = animal.growth.Level();
        animal.lastForageDay = activityDay;
        AwardResidentGrowth(index, WorldDevelopment::LifeEvent::ResourceCollected);
        forage.Finish(source.Item(), animal.growth.Level() > previousLevel);
        if (ResidentSettlement(index))
        {
            animal.carriedSupply = source.Item();
            animal.cargo = ResidentCargo::Gathered;
        }
        if (source.Depleted() && !source.KeepsTree() && !source.Nocturnal())
        {
            if (auto* actor = world.scene.Find("resource/" + std::to_string(&source - resources.data())))
            {
                actor->SetActive(false);
            }
        }
    }
    return true;
}

bool FirstLevel::UpdateResidentSupplies(World& world, size_t index, int activityDay, float dt, bool& routeUsed,
                                        bool recoveryOnly)
{
    const auto* assigned = ResidentSettlement(index);
    if (!assigned)
    {
        return false;
    }
    auto& village = settlements[assigned - settlements.data()];
    auto& animal = animals[index];
    const auto& resident = residents[index];
    const auto facility = [&](Settlement::PropKind kind) -> const Settlement::Prop*
    {
        const auto it = std::find_if(village.props.begin(), village.props.end(), [&](const auto& prop)
        {
            return prop.kind == kind && prop.IsPresent(village.funds.fundedProjects);
        });
        return it != village.props.end() ? &*it : nullptr;
    };
    using Kind = Settlement::PropKind;
    const auto* shelf = facility(Kind::Shelf);
    const auto* rack = facility(Kind::DryingRack);
    const bool canRoast = village.funds.fundedProjects >= WorldDevelopment::VillagePlazaFireStage;
    const auto profession = ResidentProfessionAt(index);
    const bool cook = profession == WorldDevelopment::ResidentProfession::Cook;
    const auto countIndex = [](ResourceItem item) { return static_cast<size_t>(item); };
    const bool carrying = animal.carriedSupply != ResourceItem::Count;
    const VillageForgeRecipe* recipe = nullptr;
    enum class Task { Deposit, Fetch, Dry, Roast, CollectDried, Display, Eat, FetchForge, Forge, Equip, UseWood };
    Task task = Task::Deposit;
    ResourceItem item = animal.carriedSupply;
    Vec3 station = village.plaza;
    bool eatFromStock = false;
    if (recoveryOnly)
    {
        item = ResourceItem::Count;
        for (const auto food : VillageMeals)
        {
            if (shelf && village.CanTake(food, world.elapsed))
            {
                item = food;
                station = shelf->position;
                break;
            }
        }
        if (item == ResourceItem::Count)
        {
            for (const auto food : VillageMeals)
            {
                if (village.stock[countIndex(food)] > 0)
                {
                    item = food;
                    eatFromStock = true;
                    break;
                }
            }
        }
        task = Task::Eat;
    }
    else if (carrying && animal.cargo == ResidentCargo::ForgeMaterials && shelf)
    {
        station = village.workshop;
        task = Task::Forge;
    }
    else if (carrying && animal.cargo == ResidentCargo::WorkshopWood)
    {
        station = village.workshop;
        task = Task::UseWood;
    }
    else if (carrying && animal.cargo == ResidentCargo::Prepared && shelf)
    {
        station = shelf->position;
        task = Task::Display;
    }
    else if (carrying && animal.cargo == ResidentCargo::Ingredient && cook && shelf)
    {
        if (rack && village.drying == ResourceItem::Count && item != ResourceItem::Coconut)
        {
            station = rack->position;
            task = Task::Dry;
        }
        else if (canRoast && (item == ResourceItem::Banana || item == ResourceItem::Coconut))
        {
            station = village.PlazaFire();
            task = Task::Roast;
        }
    }
    else if (!carrying)
    {
        if (item == ResourceItem::Count && shelf)
        {
            using Profession = WorldDevelopment::ResidentProfession;
            const bool mason = profession == Profession::Mason;
            const bool guard = profession == Profession::PatrolGuard;
            const bool fighter = guard || (!cook && profession != Profession::Blacksmith &&
                                           animal.growth.Level() >= WorldDevelopment::ResidentWeaponLevel);
            const bool carpenter = profession == Profession::Carpenter;
            for (const auto output : {ResourceItem::Axe, ResourceItem::Pickaxe, ResourceItem::Staff,
                                      ResourceItem::ShellVest, ResourceItem::Wood})
            {
                const bool needed = (output == ResourceItem::Axe && carpenter && !animal.hasVillageAxe) ||
                                    (output == ResourceItem::Pickaxe && mason && !animal.hasVillagePickaxe) ||
                                    (output == ResourceItem::Staff && fighter && !animal.hasVillageWeapon) ||
                                    (output == ResourceItem::ShellVest && !animal.hasVillageArmor) ||
                                    (output == ResourceItem::Wood && carpenter);
                if (needed && village.CanTake(output, world.elapsed))
                {
                    item = output;
                    station = shelf->position;
                    task = Task::Equip;
                    break;
                }
            }
            if (item == ResourceItem::Count && profession == Profession::Blacksmith)
            {
                int carpentersWithoutAxe = 0;
                int masonsWithoutPickaxe = 0;
                for (size_t i = 0; i < animals.size(); ++i)
                {
                    const auto& member = animals[i];
                    if (member.vitality <= 0 || ResidentSettlement(i) != &village)
                    {
                        continue;
                    }
                    const auto job = ResidentProfessionAt(i);
                    carpentersWithoutAxe += job == Profession::Carpenter && !member.hasVillageAxe;
                    masonsWithoutPickaxe += job == Profession::Mason && !member.hasVillagePickaxe;
                }
                recipe = NextVillageForgeRecipe(village, carpentersWithoutAxe, masonsWithoutPickaxe);
                if (recipe)
                {
                    item = recipe->output;
                    task = Task::FetchForge;
                }
            }
        }
        if (item == ResourceItem::Count && cook && shelf)
        {
            if (rack && village.drying != ResourceItem::Count && world.elapsed >= village.dryingReadyAt)
            {
                item = village.drying;
                station = rack->position;
                task = Task::CollectDried;
            }
            else
            {
                for (const auto ingredient : {ResourceItem::Banana, ResourceItem::Coconut,
                                              ResourceItem::Mushroom, ResourceItem::Seaweed})
                {
                    const bool dryable = rack && village.drying == ResourceItem::Count &&
                                         ingredient != ResourceItem::Coconut;
                    const bool roastable = canRoast &&
                        (ingredient == ResourceItem::Banana || ingredient == ResourceItem::Coconut);
                    if ((dryable || roastable) && village.stock[countIndex(ingredient)] > 0)
                    {
                        item = ingredient;
                        task = Task::Fetch;
                        break;
                    }
                }
            }
        }
        if (item == ResourceItem::Count && shelf &&
            (animal.vitality < ResidentMaxVitality(index) || animal.lastMealDay != activityDay))
        {
            for (const auto food : VillageMeals)
            {
                if (village.CanTake(food, world.elapsed))
                {
                    item = food;
                    station = shelf->position;
                    task = Task::Eat;
                    break;
                }
            }
        }
    }

    if (item == ResourceItem::Count)
    {
        if (!recoveryOnly)
        {
            animal.supplyRoute.clear();
        }
        return false;
    }
    constexpr float reach = 3.4f;
    if (Distance(resident.position, station) > reach)
    {
        if (Distance(animal.supplyStation, station) > .1f)
        {
            animal.supplyRoute.clear();
            animal.supplyStation = station;
            animal.supplyRetry = 0.f;
        }
        if (animal.supplyRoute.empty())
        {
            animal.supplyRetry = std::max(0.f, animal.supplyRetry - dt);
            if (routeUsed || animal.supplyRetry > 0.f)
            {
                return false;
            }
            routeUsed = true;
            animal.supplyRetry = 2.f;
            float nearest = std::numeric_limits<float>::max();
            Vec3 approach{};
            for (int direction = 0; direction < 8; ++direction)
            {
                const float angle = direction * .78539816f;
                const Vec3 point = station + Vec3{3.1f * std::cos(angle), -station.y, 3.1f * std::sin(angle)};
                if (!CanWalk(point))
                {
                    continue;
                }
                const float distance = Distance(point, resident.position) +
                                       (ClearSegment(resident.position, point) ? 0.f : 20.f);
                if (distance < nearest)
                {
                    nearest = distance;
                    approach = point;
                }
            }
            if (nearest < std::numeric_limits<float>::max())
            {
                animal.supplyRoute = ResidentRoute(resident.position, approach);
            }
            if (animal.supplyRoute.empty())
            {
                return false;
            }
        }
        animal.forage.Cancel();
        animal.dailyRoute.clear();
        if (MoveResidentStep(index, animal.supplyRoute.back(), 1.85f, dt))
        {
            animal.supplyRoute.pop_back();
        }
        else if (dt > 0.f && !animal.walking && !animal.MovementRecoveryPending())
        {
            animal.supplyRoute.clear();
            return false;
        }
        return true;
    }

    animal.supplyRoute.clear();
    animal.forage.Cancel();
    animal.dailyRoute.clear();
    const auto slot = countIndex(item);
    const bool producing = task == Task::Forge || task == Task::Roast || task == Task::Dry;
    if (producing)
    {
        const Vec3 facing = station - resident.position;
        animal.heading = std::atan2(facing.x, facing.z);
        if (!animal.production.Ready(item, world.elapsed, WorldDevelopment::ProfessionStats(profession).production))
        {
            return true;
        }
    }
    const auto clearCargo = [&]() { animal.carriedSupply = ResourceItem::Count; };
    switch (task)
    {
    case Task::Deposit:
        if (village.stock[slot] >= Settlement::SupplyLimit)
        {
            return false;
        }
        ++village.stock[slot];
        if (animal.cargo == ResidentCargo::Gathered)
        {
            PaySettlementIncome(index, WorldDevelopment::SalePrice(item));
        }
        clearCargo();
        RecordMonitorEvent("settlement-logistics", resident.name, "마을 상자 입고 · " + std::string(HarvestableObject::Name(item)));
        break;
    case Task::FetchForge:
        for (const auto& input : recipe->materials)
        {
            if (input.count > 0)
            {
                village.stock[countIndex(input.item)] -= input.count;
            }
        }
        animal.carriedSupply = item;
        animal.cargo = item == ResourceItem::Wood ? ResidentCargo::Prepared : ResidentCargo::ForgeMaterials;
        RecordMonitorEvent("settlement-logistics", resident.name,
                           "마을 상자 출고 · " + std::string(HarvestableObject::Name(item)) +
                               (item == ResourceItem::Wood ? "" : " 제작 재료"));
        break;
    case Task::Forge:
        animal.cargo = ResidentCargo::Prepared;
        RecordMonitorEvent("settlement-logistics", resident.name, "대장간 제작 · " + std::string(HarvestableObject::Name(item)));
        break;
    case Task::Equip:
        --village.display[slot];
        if (item == ResourceItem::Wood)
        {
            animal.carriedSupply = item;
            animal.cargo = ResidentCargo::WorkshopWood;
        }
        else
        {
            animal.hasVillageAxe |= item == ResourceItem::Axe;
            animal.hasVillagePickaxe |= item == ResourceItem::Pickaxe;
            animal.hasVillageWeapon |= item == ResourceItem::Staff;
            animal.hasVillageArmor |= item == ResourceItem::ShellVest;
        }
        RecordMonitorEvent("settlement-logistics", resident.name, "진열대 수령 · " + std::string(HarvestableObject::Name(item)));
        break;
    case Task::UseWood:
        clearCargo();
        AwardResidentGrowth(index, WorldDevelopment::LifeEvent::WorkCompleted);
        RecordMonitorEvent("settlement-logistics", resident.name, "목재를 사용해 작업장 보수");
        break;
    case Task::Fetch:
        --village.stock[slot];
        animal.carriedSupply = item;
        animal.cargo = ResidentCargo::Ingredient;
        RecordMonitorEvent("settlement-logistics", resident.name,
                           "마을 상자 출고 · " + std::string(HarvestableObject::Name(item)));
        break;
    case Task::Dry:
        village.drying = item;
        village.dryingReadyAt = world.elapsed + TimeWeatherManager::Instance().Settings().secondsPerDay * .5;
        clearCargo();
        RecordMonitorEvent("settlement-logistics", resident.name, "건조대에 올림 · " + std::string(HarvestableObject::Name(item)));
        break;
    case Task::Roast:
        animal.carriedSupply = item == ResourceItem::Banana ? ResourceItem::RoastedBanana : ResourceItem::RoastedCoconut;
        animal.cargo = ResidentCargo::Prepared;
        RecordMonitorEvent("settlement-logistics", resident.name,
                           "모닥불 조리 · " + std::string(HarvestableObject::Name(animal.carriedSupply)));
        break;
    case Task::CollectDried:
        village.drying = ResourceItem::Count;
        village.dryingReadyAt = 0.;
        animal.carriedSupply = item;
        animal.cargo = ResidentCargo::Prepared;
        break;
    case Task::Display:
        if (!village.PutOnDisplay(item, world.elapsed))
        {
            return false;
        }
        clearCargo();
        RecordMonitorEvent("settlement-logistics", resident.name, "진열대 비치 · " + std::string(HarvestableObject::Name(item)));
        break;
    case Task::Eat:
        --(eatFromStock ? village.stock : village.display)[slot];
        animal.lastMealDay = activityDay;
        animal.vitality += std::min(ResidentMaxVitality(index) - animal.vitality, std::max(5, ItemNutrition(item).health));
        RecordMonitorEvent("settlement-logistics", resident.name, "진열대 음식 섭취 · " + std::string(HarvestableObject::Name(item)));
        break;
    }
    return true;
}

bool FirstLevel::UpdateResidentExpedition(size_t index, int activityDay, float dt, bool& routeUsed)
{
    using Phase = ResidentExpedition::Phase;
    auto& animal = animals[index];
    auto& trip = animal.expedition;
    auto& resident = residents[index];
    const auto* village = ResidentSettlement(index);
    if (!village || !WorldDevelopment::ExploresForVillage(ResidentProfessionAt(index)) ||
        animal.dailyPhase != ResidentDailyPhase::Errand)
    {
        if (trip.phase != Phase::None)
        {
            animal.dailyRoute.clear();
            trip.phase = Phase::None;
        }
        return false;
    }
    if (trip.phase == Phase::None)
    {
        if (trip.lastDay == activityDay || routeUsed || animal.carriedSupply != ResourceItem::Count)
        {
            return false;
        }
        routeUsed = true;
        const float heading = ((seed + index * 137 + static_cast<unsigned>(activityDay) * 97) % 360) * .01745329252f;
        const Vec3 desired = village->plaza + Vec3{std::cos(heading), 0, std::sin(heading)} * 34.f;
        Vec3 destination{};
        float best = std::numeric_limits<float>::max();
        for (int cell = 0; cell < CellCount; ++cell)
        {
            const Vec3 point = CellCenter(cell);
            const float radius = Distance(point, village->plaza);
            const float score = Distance(point, desired);
            if (cells[cell] == 0 && radius >= 24.f && radius <= 42.f && score < best && CanWalk(point))
            {
                best = score;
                destination = point;
            }
        }
        trip.lastDay = activityDay;
        if (best == std::numeric_limits<float>::max())
        {
            return false;
        }
        auto route = ResidentRoute(resident.position, destination);
        if (route.empty())
        {
            return false;
        }
        animal.forage.Cancel();
        animal.dailyRoute = std::move(route);
        trip.phase = Phase::Scout;
        trip.destination = destination;
        trip.remaining = 36.f;
    }
    trip.remaining -= dt;
    if (trip.phase == Phase::Scout &&
        (trip.remaining <= 0.f || Distance(resident.position, trip.destination) <= .3f))
    {
        trip.phase = Phase::Return;
        trip.destination = resident.home;
        trip.remaining = 38.f;
        animal.dailyRoute.clear();
    }
    if (trip.phase == Phase::Return &&
        (trip.remaining <= 0.f || Distance(resident.position, trip.destination) <= .3f))
    {
        trip.phase = Phase::None;
        animal.dailyRoute.clear();
        animal.dailyArrived = false;
        return false;
    }
    if (animal.dailyRoute.empty() && !routeUsed)
    {
        routeUsed = true;
        animal.dailyRoute = ResidentRoute(resident.position, trip.destination);
    }
    if (!animal.dailyRoute.empty() && MoveResidentStep(index, animal.dailyRoute.back(), 2.1f, dt))
    {
        animal.dailyRoute.pop_back();
    }
    else if (dt > 0.f && !animal.walking && !animal.MovementRecoveryPending())
    {
        animal.dailyRoute.clear();
    }
    return true;
}

bool FirstLevel::UpdateResidentRoutine(World& world, size_t index, int activityDay, float dt,
                                      bool& routeUsed)
{
    auto& animal = animals[index];
    const auto& resident = residents[index];
    if (Distance(resident.position, world.player) > 48.f)
    {
        return false;
    }
    const auto profession = ResidentProfessionAt(index);
    const bool guarding = profession == WorldDevelopment::ResidentProfession::PatrolGuard;
    if ((!guarding || animal.forage.target >= 0) && UpdateResidentForage(world, index, activityDay, dt, routeUsed))
    {
        return true;
    }
    if (animal.dailyArrived)
    {
        if (!guarding)
        {
            return false;
        }
        animal.dailyRetry = std::max(0.f, animal.dailyRetry - dt);
        if (animal.dailyRetry > 0.f)
        {
            return UpdateResidentForage(world, index, activityDay, dt, routeUsed);
        }
        animal.dailyArrived = false;
    }
    if (animal.dailyRoute.empty())
    {
        animal.dailyRetry = std::max(0.f, animal.dailyRetry - dt);
        if (routeUsed || animal.dailyRetry > 0.f)
        {
            return guarding && UpdateResidentForage(world, index, activityDay, dt, routeUsed);
        }
        routeUsed = true;
        animal.dailyRetry = 4.f;
        const bool patrol = guarding || animal.dailyPhase == ResidentDailyPhase::Errand;
        const Vec3 origin = resident.home;
        const auto* village = ResidentSettlement(index);
        const unsigned patrolTurn = guarding ? static_cast<unsigned>(std::fmod(world.elapsed / 4., 8.)) : 0;
        const float angle = static_cast<float>((seed + index * 137 + patrolTurn * 45) % 360) * .01745329252f;
        Vec3 desired = origin + Vec3{std::cos(angle), 0.f, std::sin(angle)} * (patrol ? 14.f : 5.f);
        if (village)
        {
            const Vec3 activity = patrol ? village->plaza
                                 : village->funds.fundedProjects >= 4 ? village->workshop : origin;
            desired = activity + Vec3{std::cos(angle), 0.f, std::sin(angle)} * (patrol ? 4.f : 3.f);
        }
        Vec3 lantern;
        if (index == RenResident && !patrol && ResidentLantern(lantern) && Distance(origin, lantern) < 38.f)
        {
            desired = lantern;
        }
        if (patrol && !guarding && animal.species == AnimalSpecies::Rabbit)
        {
            float closest = 25.f;
            for (size_t i = 0; i < animals.size(); ++i)
            {
                if (i == index || animals[i].species != AnimalSpecies::Rabbit || animals[i].visitingBase ||
                    animals[i].schedule != ResidentSchedule::Outdoors)
                {
                    continue;
                }
                const float distance = Distance(origin, residents[i].position);
                if (distance > 3.f && distance < closest)
                {
                    closest = distance;
                    desired = residents[i].position + (origin - residents[i].position) * (2.2f / distance);
                }
            }
        }
        if (patrol && !guarding && animal.species == AnimalSpecies::Bear)
        {
            float closest = 28.f;
            for (int edge = 1; edge < Side - 1; ++edge)
            {
                for (const int cell : {edge, (Side - 1) * Side + edge, edge * Side, edge * Side + Side - 1})
                {
                    const Vec3 site = CellCenter(cell);
                    const float distance = Distance(origin, site);
                    if (distance < closest && cells[cell] == 0 && CanWalk(site))
                    {
                        closest = distance;
                        desired = site;
                    }
                }
            }
        }
        Vec3 goal = origin;
        float best = std::numeric_limits<float>::max();
        for (int cell = 0; cell < CellCount; ++cell)
        {
            if (cells[cell] != 0)
            {
                continue;
            }
            const Vec3 point = CellCenter(cell);
            const float distance = Distance(point, desired);
            if (distance < best && (patrol || index == RenResident || Distance(point, origin) <= 22.f) &&
                CanWalk(point))
            {
                goal = point;
                best = distance;
            }
        }
        if (best < 2.f && CanWalk(desired))
        {
            goal = desired;
        }
        animal.dailyRoute = ResidentRoute(resident.position, goal);
        if (animal.dailyRoute.empty())
        {
            return false;
        }
    }
    if (MoveResidentStep(index, animal.dailyRoute.back(), 1.65f, dt))
    {
        animal.dailyRoute.pop_back();
        animal.dailyArrived = animal.dailyRoute.empty();
    }
    else if (dt > 0.f && !animal.walking && !animal.MovementRecoveryPending())
    {
        animal.dailyRoute.clear();
    }
    return true;
}

bool FirstLevel::UpdateResidentGarden(World& world, size_t index, float dt, bool& routeUsed)
{
    using Phase = VillageGardenDuty::Phase;
    using Kind = Settlement::PropKind;
    auto& animal = animals[index];
    auto& duty = animal.gardenDuty;
    const Vec3 position = residents[index].position;
    const auto* assigned = ResidentSettlement(index);
    if (!assigned || assigned->funds.fundedProjects < WorldDevelopment::VillageGardenStage ||
        world.elapsed < assigned->gardenReadyAt || TimeWeatherManager::Instance().State().LakeFrozen())
    {
        duty.Reset();
        animal.gardenRoute.clear();
        return false;
    }
    duty.retry = std::max(0.f, duty.retry - dt);
    if (duty.retry > 0.f)
    {
        return false;
    }
    auto& village = settlements[assigned - settlements.data()];
    const auto bucket = std::find_if(village.props.begin(), village.props.end(), [](const auto& prop)
    {
        return prop.kind == Kind::WaterBucket;
    });
    if (bucket == village.props.end() || !village.ClaimGarden(std::to_string(index), world.elapsed))
    {
        duty.Reset();
        animal.gardenRoute.clear();
        return false;
    }
    const Vec3 destinations[] = {bucket->position, duty.shore, village.garden, village.plaza};
    Vec3 target = destinations[static_cast<size_t>(duty.phase)];
    target.y = 0.f;
    const float reach = duty.phase == Phase::Pond ? .22f : 2.4f;
    if (Distance(position, target) > reach)
    {
        if (animal.gardenRoute.empty())
        {
            if (routeUsed)
            {
                return false;
            }
            routeUsed = true;
            Vec3 approach = target;
            if (duty.phase != Phase::Pond)
            {
                float best = std::numeric_limits<float>::max();
                for (int side = 0; side < 8; ++side)
                {
                    const float angle = side * .78539816f;
                    const Vec3 candidate = target + Vec3{2.15f * std::cos(angle), 0, 2.15f * std::sin(angle)};
                    const float score = Distance(position, candidate) + (ClearSegment(position, candidate) ? 0.f : 30.f);
                    if (CanWalk(candidate) && score < best)
                    {
                        approach = candidate;
                        best = score;
                    }
                }
            }
            animal.gardenRoute = ResidentRoute(position, approach);
        }
        if (animal.gardenRoute.empty())
        {
            duty.Reset(12.f);
            return false;
        }
        if (MoveResidentStep(index, animal.gardenRoute.back(), 1.85f, dt))
        {
            animal.gardenRoute.pop_back();
        }
        else if (dt > 0.f && !animal.walking && !animal.MovementRecoveryPending())
        {
            duty.Reset(12.f);
            animal.gardenRoute.clear();
            return false;
        }
        duty.active = true;
        if (animal.facilityRest.prop >= 0)
        {
            animal.facilityRest.End();
        }
        animal.forage.Cancel();
        return true;
    }

    duty.active = true;
    animal.gardenRoute.clear();
    animal.forage.Cancel();
    if (animal.facilityRest.prop >= 0)
    {
        animal.facilityRest.End();
    }
    switch (duty.phase)
    {
    case Phase::Bucket:
    {
        const Vec3 shores[] = {{2.45f, 0, 0}, {-2.45f, 0, 0}, {0, 0, 2.45f}, {0, 0, -2.45f}};
        float best = std::numeric_limits<float>::max();
        for (int cell = 0; cell < CellCount; ++cell)
        {
            if (cells[cell] != 2 || Distance(village.plaza, CellCenter(cell)) > VillageGardenDuty::SearchRadius)
            {
                continue;
            }
            for (const Vec3 offset : shores)
            {
                const Vec3 candidate = CellCenter(cell) + offset;
                const int bank = CellIndex(candidate);
                if (bank >= 0 && cells[bank] != 2 && CanWalk(candidate))
                {
                    const float score = Distance(position, candidate) + (ClearSegment(position, candidate) ? 0.f : 30.f);
                    if (score < best)
                    {
                        best = score;
                        duty.shore = candidate;
                    }
                }
            }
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
        animal.heading = std::atan2(target.x - position.x, target.z - position.z);
        duty.watering += dt;
        if (duty.watering >= VillageGardenDuty::WateringSeconds)
        {
            village.gardenBucketAway = false;
            duty.phase = Phase::Chest;
        }
        break;
    case Phase::Chest:
        if (village.StoreGardenHarvest(world.elapsed))
        {
            AwardResidentGrowth(index, WorldDevelopment::LifeEvent::WorkCompleted);
            RecordMonitorEvent("settlement-logistics", residents[index].name, "당근 3개 수확 · 마을 상자 입고");
        }
        duty.Reset(12.f);
        break;
    }
    return true;
}

bool FirstLevel::UpdateResidentFacilityRest(size_t index, float dt, bool& routeUsed)
{
    auto& animal = animals[index];
    auto& rest = animal.facilityRest;
    auto& resident = residents[index];
    const auto* village = ResidentSettlement(index);
    if (!village || animal.visitingBase)
    {
        return false;
    }
    const int maximum = ResidentMaxVitality(index);
    const bool needsRecovery = ResidentNeedsRecovery(animal.vitality, maximum);
    if (needsRecovery && rest.prop >= 0 && rest.activity != ResidentFacilityActivity::Seat)
    {
        rest.End();
        rest.cooldown = 0.f;
        animal.dailyRoute.clear();
    }
    if (rest.prop < 0)
    {
        rest.cooldown = std::max(0.f, rest.cooldown - dt);
        if (rest.cooldown > 0.f || routeUsed ||
            (!needsRecovery && (animal.forage.target >= 0 || animal.carriedSupply != ResourceItem::Count)))
        {
            return false;
        }
        using Kind = Settlement::PropKind;
        constexpr Kind choices[] = {Kind::RockingChair, Kind::Campfire, Kind::Garden};
        for (size_t option = 0; option < (needsRecovery ? 1 : std::size(choices)); ++option)
        {
            const auto preference = needsRecovery ? 0 : (rest.visits + option) % std::size(choices);
            for (size_t i = 0; i < village->props.size(); ++i)
            {
                const auto& prop = village->props[i];
                if (prop.kind != choices[preference] || !prop.IsPresent(village->funds.fundedProjects) ||
                    Distance(resident.position, prop.position) > 20.f ||
                    std::any_of(animals.begin(), animals.end(), [&](const auto& other)
                    {
                        return other.facilityRest.prop == static_cast<int>(i) &&
                               Distance(other.facilityRest.seat, prop.position) < .1f;
                    }))
                {
                    continue;
                }
                const float clearance = std::max(CellSize * .55f,
                                                 std::max(prop.collider.halfX, prop.collider.halfZ) + .75f);
                const float yaw = prop.yaw;
                const Vec3 approach = prop.position + Vec3{clearance * std::sin(yaw), -prop.position.y,
                                                          clearance * std::cos(yaw)};
                if (!CanWalk(approach))
                {
                    continue;
                }
                routeUsed = true;
                animal.dailyRoute = ResidentRoute(resident.position, approach);
                if (animal.dailyRoute.empty() && Distance(resident.position, approach) > .16f)
                {
                    rest.End();
                    return false;
                }
                animal.forage.Cancel();
                rest.prop = static_cast<int>(i);
                rest.activity = static_cast<ResidentFacilityActivity>(preference);
                rest.approach = approach;
                rest.seat = prop.position;
                rest.yaw = yaw;
                ++rest.visits;
                animal.dailyArrived = false;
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
    if (!village->props[rest.prop].IsPresent(village->funds.fundedProjects))
    {
        animal.dailyRoute.clear();
        rest.End();
        return false;
    }
    if (!animal.dailyRoute.empty())
    {
        rest.approachTime += dt;
        if (MoveResidentStep(index, animal.dailyRoute.back(), 1.65f, dt))
        {
            animal.dailyRoute.pop_back();
        }
        if (rest.approachTime >= 15.f || (dt > 0.f && !animal.walking && !animal.dailyRoute.empty() &&
                                          !animal.MovementRecoveryPending()))
        {
            animal.dailyRoute.clear();
            rest.End();
        }
        return true;
    }
    if (Distance(resident.position, rest.approach) > .18f)
    {
        rest.End();
        return false;
    }
    animal.heading = rest.activity == ResidentFacilityActivity::Seat ? rest.yaw : rest.yaw + 3.14159265f;
    const bool resting = rest.Advance(dt);
    if (!resting && rest.activity == ResidentFacilityActivity::Seat)
    {
        animal.vitality = std::min(maximum, animal.vitality + ResidentChairRecovery(maximum));
        return true;
    }
    return resting;
}

void FirstLevel::SpawnResidentSuccessor(size_t index)
{
    auto& animal = animals[index];
    const auto& previous = animal;
    AnimalNPC successor;
    successor.species = previous.species;
    successor.house = previous.house;
    successor.recruitedHouse = previous.recruitedHouse;
    successor.recruitedRank = previous.recruitedRank;
    successor.recruitmentOriginHouse = previous.recruitmentOriginHouse;
    successor.settlementArrivalStage = previous.settlementArrivalStage;
    successor.hasHabitat = previous.hasHabitat;
    successor.affection = previous.affection;
    successor.rewardStage = previous.rewardStage;
    successor.succession = previous.succession + 1;
    successor.wanderSeed = seed + static_cast<unsigned>(index) + successor.succession;
    successor.appearance = ResidentAppearance::Variant(successor.species, successor.wanderSeed);
    animal = std::move(successor);
    animal.vitality = ResidentMaxVitality(index);
    residents[index].position = residents[index].home;
    animal.activityOrigin = residents[index].home;
}

void FirstLevel::UpdateResidents(World& world, float dt)
{
    CpuScope scope(CpuMetric::Residents);
    residentRecoveryRoutes = 2;
    const auto& climate = TimeWeatherManager::Instance().State();
    const int day = static_cast<int>(climate.dayOfYear);
    const int yearDays = static_cast<int>(TimeWeatherManager::Instance().Settings().daysPerSeason * 4);
    const int activityDay = climate.hour < climate.sunrise ? (day + yearDays - 1) % yearDays : day;
    if (streamConversationDay != climate.dayOfYear)
    {
        rewardedStreamConversations.clear();
        streamConversationDay = climate.dayOfYear;
    }
    for (auto& animal : animals)
    {
        if (animal.lastConversationDay != day)
        {
            animal.lastConversationDay = -1;
        }
    }
    // Whole levels keep isolated high-XP residents from setting the world's pace.
    std::int64_t average = 0, remainder = 0;
    const auto count = static_cast<std::int64_t>(animals.size());
    for (const auto& animal : animals)
    {
        const auto levels = animal.growth.Level() - 1;
        average += levels / count;
        remainder += levels % count;
    }
    infiniteWorld.SetResidentBaseline(count ? WorldDevelopment::ActorGrowth::Threshold(1 + average + remainder / count) : 0);
    const auto baseline = infiniteWorld.GrowthBaseline(world.elapsed);
    // Shelter selection may use the existing route finder. Limit searches across the whole update.
    bool searchedShelter = false;
    bool searchedFurniture = false;
    bool searchedStormHome = false;
    bool searchedRoutine = false;
    const bool storm = climate.HasPrecipitation();
    std::array<bool, 6> stormOutdoorSpecies{};
    std::vector<int> villageDutyCount(settlements.size());
    for (size_t i = 0; i < residents.size(); ++i)
    {
        const auto name = "resident/" + std::to_string(i);
        auto& resident = residents[i];
        auto& animal = animals[i];
        if (animal.settlementArrivalStage > 0 && !animal.hasHabitat)
        {
            continue;
        }
        if (animal.vitality <= 0 && ResidentSettlement(i) && !animal.visitingBase &&
            animal.successorAt >= 0.)
        {
            continue;
        }
        if (animal.successorAt >= 0.)
        {
            if (world.elapsed < animal.successorAt)
            {
                continue;
            }
            SpawnResidentSuccessor(i);
            RecordMonitorEvent("resident-life", resident.name, "후임 부임 · 일과 승계");
        }
        if (baseline > animal.growth.experience)
        {
            const int previousVitality = animal.vitality;
            const int previousMaximum = ResidentMaxVitality(i);
            animal.growth.CatchUp(baseline, animal.vitality);
            animal.vitality = WorldDevelopment::AdjustResidentHealth(
                previousVitality, previousMaximum, ResidentMaxVitality(i));
        }
        const float moveScale = WorldDevelopment::ProfessionStats(ResidentProfessionAt(i)).moveSpeed / 100.f;
        if (!animal.movementAttempted)
        {
            animal.moveStall = 0.f;
            animal.detouring = false;
        }
        animal.movementAttempted = false;
        animal.walking = false;
        animal.running = false;
        animal.strikeTimer = std::max(0.f, animal.strikeTimer - dt);
        animal.hitVisual = std::max(0.f, animal.hitVisual - dt);
        animal.forage.wait = std::max(0.f, animal.forage.wait - dt);
        animal.forage.blockedTime = std::max(0.f, animal.forage.blockedTime - dt);
        animal.forage.collected = std::max(0.f, animal.forage.collected - dt);
        Biome habitat{};
        const bool hasHabitatType = animal.PreferredBiome(habitat);
        const bool onSchedule = ResidentOnSchedule(animal, climate);
        const auto* village = ResidentSettlement(i);
        const bool mayor = village && village->mayor == static_cast<int>(i);
        bool villageDuty = mayor;
        if (village && !mayor && animal.hasHabitat && animal.vitality > 0 && !animal.visitingBase &&
            (!onSchedule || storm))
        {
            auto& assigned = villageDutyCount[village - settlements.data()];
            villageDuty = assigned < WorldDevelopment::VillageDutyResidents;
            assigned += villageDuty;
        }
        if (village && !mayor && !animal.visitingBase)
        {
            animal.villageDefense.UpdateRetreat(animal.vitality, ResidentMaxVitality(i), world.elapsed);
        }
        const bool onVillageRound = villageDuty && (!onSchedule || storm);
        const double activityHour = climate.hour < climate.sunrise ? climate.hour + 24. : climate.hour;
        const double errandStart = animal.species == AnimalSpecies::Owl ? 23. :
                                   animal.species == AnimalSpecies::Rabbit ? 17. : 12.;
        const auto phase = animal.visitingBase ? ResidentDailyPhase::Visit :
                           !onSchedule ? ResidentDailyPhase::Rest :
                           activityHour < errandStart + static_cast<double>(i % 3) * .5
                               ? ResidentDailyPhase::Work : ResidentDailyPhase::Errand;
        if (phase == ResidentDailyPhase::Errand && animal.hasHabitat && animal.vitality > 0 &&
            animal.lastWorkDay != activityDay)
        {
            animal.lastWorkDay = activityDay;
            AwardResidentGrowth(i, WorldDevelopment::LifeEvent::WorkCompleted);
            PaySettlementIncome(i, 12);
            const auto result = i == BrunoResident ? "등불 손질 완료 · 해가 지면 숲길 점등"
                                                    : "작업을 마치고 다음 일과를 시작";
            RecordMonitorEvent("resident-life", resident.name, result);
        }
        if (animal.facilityRest.prop >= 0 && (phase == ResidentDailyPhase::Rest || storm || animal.visitingBase))
        {
            animal.facilityRest.End();
            animal.dailyRoute.clear();
        }
        if (phase != animal.dailyPhase)
        {
            animal.forage.Cancel();
            animal.dailyPhase = phase;
            animal.expedition.phase = ResidentExpedition::Phase::None;
            animal.dailyRoute.clear();
            animal.dailyArrived = false;
            animal.dailyRetry = 0.f;
        }
        ResidentShelter shelter = ResidentShelter::None;
        if (hasHabitatType && (animal.visitingBase || ResidentOnSchedule(animal, climate)))
        {
            shelter = storm ? ResidentShelter::Precipitation :
                      climate.hour >= 12. && climate.hour < 18. && animal.IsHot(climate)
                          ? ResidentShelter::Shade : ResidentShelter::None;
        }
        if (shelter != animal.shelter)
        {
            if (mayor)
            {
                animal.dailyRoute.clear();
            }
            if (animal.forage.target >= 0)
            {
                animal.forage.Cancel();
                animal.dailyRoute.clear();
            }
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
                                 residentTrade.resident == static_cast<int>(i) ||
                                 (speakingResident == static_cast<int>(i) && conversationGestureRemaining > 0.f) ||
                                 (giftExchange.resident == static_cast<int>(i) && giftExchange.remaining > 0.f);
            const bool regularSchedule = onSchedule;
            const bool tutorialRabbit = baseTutorial.stage == BaseTutorialStage::Greeting &&
                                        animal.species == AnimalSpecies::Rabbit;
            // Keep an outdoor resident of each scheduled species, then split the rest.
            const auto species = static_cast<unsigned>(animal.species);
            const bool firstOutdoor = regularSchedule && storm && !stormOutdoorSpecies[species];
            stormOutdoorSpecies[species] |= regularSchedule && storm && !mayor;
            const bool stormRetreat = regularSchedule && storm && !firstOutdoor &&
                                      i % 2 == 0 && !tutorialRabbit && !villageDuty;
            const bool scheduled = animal.villageDefense.retreating || villageDuty ||
                                   (regularSchedule && !stormRetreat);
            animal.stormReturnRetry = stormRetreat ? std::max(0.f, animal.stormReturnRetry - dt) : 0.f;
            if (!regularSchedule && animal.schedule == ResidentSchedule::Uninitialized)
            {
                animal.schedule = ResidentSchedule::Indoors;
            }
            if ((scheduled || (stormRetreat && !animal.hasAppeared)) && animal.schedule != ResidentSchedule::Outdoors)
            {
                const bool wantsDoor = animal.schedule == ResidentSchedule::Indoors || !animal.hasAppeared;
                const auto canExitAt = [&](Vec3 exit)
                {
                    const int cell = CellIndex(exit);
                    return cell >= 0 && (!hasHabitatType || groundBiomes[cell] == habitat) &&
                           Distance(exit, world.player) >= 1.4f && CanWalk(exit) &&
                           std::none_of(residents.begin(), residents.end(), [&](const auto& other)
                           {
                               const size_t index = static_cast<size_t>(&other - residents.data());
                               return index != i && animals[index].schedule == ResidentSchedule::Outdoors &&
                                      Distance(exit, other.position) < 1.6f;
                           });
                };
                bool usedDoor = false;
                if (wantsDoor)
                {
                    const auto* village = ResidentSettlement(i);
                    const int previousHouse = village || animal.returnHouse < 0 ? animal.house : animal.returnHouse;
                    const Vec3 origin = resident.home;
                    float nearest = 28.f;
                    for (size_t house = 0; house < houses.size(); ++house)
                    {
                        const auto houseId = "house/" + std::to_string(house);
                        if ((villageDuty && HouseSettlement(house) != village) ||
                            !world.scene.Find(houseId) || !world.ActorActive(houseId))
                        {
                            continue;
                        }
                        for (float side : {0.f, -1.25f, 1.25f})
                        {
                            const Vec3 exit = houses[house].position + houseApproachOffset + Vec3{side, 0, 0};
                            const float distance = static_cast<int>(house) == previousHouse
                                                       ? -1.f : Distance(origin, exit);
                            if (distance < nearest && canExitAt(exit))
                            {
                                resident.position = exit;
                                nearest = distance;
                                usedDoor = true;
                            }
                        }
                    }
                    if (usedDoor)
                    {
                        animal.heading = 0.f;
                    }
                    else if (animal.schedule == ResidentSchedule::Indoors)
                    {
                        resident.position = resident.home;
                    }
                }
                if (animal.species == AnimalSpecies::Owl && animal.schedule != ResidentSchedule::Returning &&
                    !usedDoor)
                {
                    resident.position = OwlDeparture(resident.home);
                }
                animal.activityOrigin = usedDoor || animal.species == AnimalSpecies::Owl
                                            ? resident.position : resident.home;
                animal.schedule = ResidentSchedule::Outdoors;
                animal.hasAppeared = true;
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
                    const auto* village = ResidentSettlement(i);
                    if (village && (house < static_cast<size_t>(village->firstHouse) ||
                                    house >= static_cast<size_t>(village->firstHouse + village->houseCount)))
                    {
                        continue;
                    }
                    const float distance = (village || !stormRetreat) && static_cast<int>(house) == animal.house
                                               ? -1.f : Distance(resident.position, approach);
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
                const float stride = std::min(remaining, dt * moveScale * (storm ? 4.2f : 2.4f));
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
        const bool talkingNow = dialogueResident == static_cast<int>(i) ||
                                residentTrade.resident == static_cast<int>(i) ||
                                (giftExchange.resident == static_cast<int>(i) && giftExchange.remaining > 0.f);
        const bool canRestAtFacility = !intro.Active() && !talkingNow && !animal.visitingBase &&
            animal.shelter == ResidentShelter::None && animal.encounter == ResidentEncounter::None &&
            animal.schedule == ResidentSchedule::Outdoors && Distance(world.player, resident.position) <= 48.f;
        if (!canRestAtFacility && animal.facilityRest.prop >= 0)
        {
            animal.facilityRest.End();
            animal.dailyRoute.clear();
        }
        if (animal.villageDefense.retreating && village && village->mayor >= 0 && !animal.visitingBase)
        {
            animal.forage.Cancel();
            if (!talkingNow)
            {
                const Vec3 refuge = residents[village->mayor].home;
                if (Distance(resident.position, refuge) <= WorldDevelopment::VillageRefugeRadius)
                {
                    animal.villageDefense.Recover(animal.vitality, ResidentMaxVitality(i), dt);
                    if (!animal.villageDefense.retreating)
                    {
                        FinishResidentEncounter(i, false);
                    }
                }
                else
                {
                    MoveResidentStep(i, refuge, 4.f, dt);
                }
            }
            continue;
        }
        if (!intro.Active() && !talkingNow && UpdateResidentEncounter(world, i, dt))
        {
            continue;
        }
        if (onVillageRound)
        {
            animal.forage.Cancel();
            if (!talkingNow)
            {
                animal.dailyRetry = std::max(0.f, animal.dailyRetry - dt);
                if (animal.dailyRoute.empty() && !searchedRoutine && animal.dailyRetry <= 0.f)
                {
                    searchedRoutine = true;
                    animal.dailyRetry = 1.f;
                    const Vec3 waypoint = WorldDevelopment::VillageDutyWaypoint(resident.home, world.elapsed, i);
                    const Vec3 goal = CanWalk(waypoint) ? waypoint : resident.home;
                    if (Distance(resident.position, goal) > .15f)
                    {
                        animal.dailyRoute = ResidentRoute(resident.position, goal);
                    }
                }
                if (!animal.dailyRoute.empty())
                {
                    if (MoveResidentStep(i, animal.dailyRoute.back(), 1.65f, dt))
                    {
                        animal.dailyRoute.pop_back();
                    }
                    else if (dt > 0.f && !animal.walking && !animal.MovementRecoveryPending())
                    {
                        animal.dailyRoute.clear();
                    }
                }
            }
            continue;
        }
        const bool needsRecovery = canRestAtFacility && ResidentNeedsRecovery(animal.vitality, ResidentMaxVitality(i));
        if (needsRecovery && UpdateResidentSupplies(world, i, activityDay, dt, searchedRoutine, true))
        {
            animal.forage.Cancel();
            if (animal.facilityRest.prop >= 0)
            {
                animal.facilityRest.End();
                animal.dailyRoute.clear();
            }
            continue;
        }
        if (needsRecovery && UpdateResidentFacilityRest(i, dt, searchedRoutine))
        {
            continue;
        }
        if (canRestAtFacility && UpdateResidentSupplies(world, i, activityDay, dt, searchedRoutine))
        {
            if (animal.facilityRest.prop >= 0)
            {
                animal.facilityRest.End();
            }
            continue;
        }
        const auto profession = ResidentProfessionAt(i);
        if (!canRestAtFacility || needsRecovery || profession != WorldDevelopment::ResidentProfession::Herbalist)
        {
            if (animal.gardenDuty.active)
            {
                animal.gardenDuty.Reset();
                animal.gardenRoute.clear();
            }
        }
        if (canRestAtFacility && !needsRecovery && profession == WorldDevelopment::ResidentProfession::Herbalist &&
            UpdateResidentGarden(world, i, dt, searchedRoutine))
        {
            continue;
        }
        const bool hasTradeTool = (profession == WorldDevelopment::ResidentProfession::Carpenter && animal.hasVillageAxe) ||
                                  (profession == WorldDevelopment::ResidentProfession::Mason && animal.hasVillagePickaxe);
        if (canRestAtFacility && hasTradeTool && animal.expedition.phase == ResidentExpedition::Phase::None &&
            UpdateResidentForage(world, i, activityDay, dt, searchedRoutine))
        {
            animal.facilityRest.End();
            continue;
        }
        if (canRestAtFacility && UpdateResidentExpedition(i, activityDay, dt, searchedRoutine))
        {
            if (animal.facilityRest.prop >= 0)
            {
                animal.facilityRest.End();
            }
            continue;
        }
        if (canRestAtFacility && !needsRecovery && UpdateResidentFacilityRest(i, dt, searchedRoutine))
        {
            continue;
        }
        if (!talkingNow && animal.dailyArrived && animal.lastForageDay != activityDay &&
            animal.shelter == ResidentShelter::None && animal.dailyPhase == ResidentDailyPhase::Errand)
        {
            animal.lastForageDay = activityDay;
            AwardResidentGrowth(i, WorldDevelopment::LifeEvent::PatrolCompleted);
        }
        if (!intro.Active() && !talkingNow && hasHabitatType && animal.hasHabitat && !animal.visitingBase &&
            animal.shelter == ResidentShelter::None && animal.dailyPhase != ResidentDailyPhase::Rest &&
            UpdateResidentRoutine(world, i, activityDay, dt, searchedRoutine))
        {
            continue;
        }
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
                const float stride = std::min(remaining, dt * moveScale * 2.1f);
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
        const Vec3 origin = animal.visitingBase ? BaseCampCenter()
                            : Terrain() == WorldTerrain::CampsiteOnly ? animal.activityOrigin : resident.home;
        const auto valid = [&](Vec3 point)
        {
            if (animal.visitingBase)
            {
                return InBaseCamp(point) && CanWalk(point);
            }
            const int cell = CellIndex(point);
            return cell >= 0 && (hurrying || cells[cell] == 0) && CanWalk(point);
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
        const float stride = std::min(remaining, dt * moveScale * (hurrying ? 3.25f : 1.65f));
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
    const bool completesTutorial = baseTutorial.stage == BaseTutorialStage::Greeting;
    CompleteBaseGreeting(completesTutorial ? 1 : gain);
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
    ShareResidentRelationship(resident);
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

void FirstLevel::ShareResidentRelationship(size_t resident)
{
    const auto& source = animals[resident];
    for (auto& peer : animals)
    {
        if (peer.species == source.species)
        {
            peer.affection = source.affection;
            peer.rewardStage = source.rewardStage;
        }
    }
}

int FirstLevel::StreamResidentRelationship(const std::string& id) const
{
    const auto* visitor = infiniteWorld.FindHuman(id);
    if (!visitor || visitor->role != HumanRole::Civilian)
    {
        return -1;
    }
    const auto species = StreamResidentSpecies(InfiniteWorldManager::BiomeForChunk(
        seed, InfiniteWorldManager::Coordinate(visitor->home)));
    for (size_t i = 0; i < animals.size(); ++i)
    {
        if (animals[i].species == species)
        {
            return static_cast<int>(i);
        }
    }
    return -1;
}

int FirstLevel::TalkToStreamResident(World& world, const std::string& id)
{
    const auto* visitor = infiniteWorld.FindHuman(id);
    const int peer = StreamResidentRelationship(id);
    if (peer < 0 || !visitor || visitor->health <= 0 || !world.ActorActive(id) ||
        Distance(world.player, visitor->position) >= 3.f || !ClearSegment(world.player, visitor->position))
    {
        Notify("주민에게 가까이 다가가 주세요.");
        return 0;
    }
    if (visitor->fear > 0.f)
    {
        Notify("주민이 두려워하고 있습니다. 잠시 거리를 두어 주세요.");
        return 0;
    }
    const auto day = TimeWeatherManager::Instance().State().dayOfYear;
    if (streamConversationDay != day)
    {
        rewardedStreamConversations.clear();
        streamConversationDay = day;
    }

    auto& relationship = animals[peer];
    int gain = 0;
    if (relationship.affection < 100 && rewardedStreamConversations.insert(id).second)
    {
        gain = relationship.GainConversationAffection(stats);
    }
    ShareResidentRelationship(peer);
    Notify(std::string(SpeciesName(relationship.species)) + " · 호감도 " +
           std::to_string(relationship.affection) + "/100" +
           (gain > 0 ? " (오늘의 대화 +" + std::to_string(gain) + ")" : ""));
    CompleteBaseGreeting(baseTutorial.stage == BaseTutorialStage::Greeting ? 1 : gain);
    return gain;
}

void FirstLevel::MergeResidentRelationships()
{
    for (size_t i = 0; i < animals.size(); ++i)
    {
        auto& source = animals[i];
        for (const auto& peer : animals)
        {
            if (peer.species == source.species)
            {
                source.affection = std::max(source.affection, peer.affection);
                source.rewardStage = std::max(source.rewardStage, peer.rewardStage);
            }
        }
        ShareResidentRelationship(i);
    }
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
    return HasBaseCamp() && !animals[index].visitingBase && animals[index].affection >= 99 &&
           ResidentProfessionAt(index) != WorldDevelopment::ResidentProfession::Mayor;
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
    animal.affection = 0;
    ShareResidentRelationship(index);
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

int FirstLevel::FindCentralVillageRecruit(const Settlement& village, bool affordableOnly) const
{
    int recruit = -1;
    float nearest = 96.f;
    for (size_t i = 0; i < animals.size(); ++i)
    {
        const auto& candidate = animals[i];
        if (candidate.species != animals[village.mayor].species || candidate.vitality <= 0 ||
            !candidate.hasHabitat || candidate.visitingBase || ResidentSettlement(i) ||
            static_cast<int>(i) == dialogueResident || static_cast<int>(i) == residentTrade.resident ||
            ResidentProfessionAt(i) != WorldDevelopment::ResidentProfession::WanderingHunter ||
            (affordableOnly && village.funds.savedGold < WorldDevelopment::HunterRecruitmentPrice(candidate.growth.Level())))
        {
            continue;
        }
        const float distance = Distance(residents[i].position, village.plaza);
        if (distance < nearest)
        {
            recruit = static_cast<int>(i);
            nearest = distance;
        }
    }
    return recruit;
}

bool FirstLevel::RecruitCentralHunter(World& world, Settlement& village, size_t index)
{
    auto& candidate = animals[index];
    const int price = WorldDevelopment::HunterRecruitmentPrice(candidate.growth.Level());
    if (candidate.species != animals[village.mayor].species || candidate.vitality <= 0 ||
        !candidate.hasHabitat || candidate.visitingBase || ResidentSettlement(index) ||
        ResidentProfessionAt(index) != WorldDevelopment::ResidentProfession::WanderingHunter ||
        Distance(residents[index].position, village.plaza) >= 96.f || village.funds.savedGold < price)
    {
        return false;
    }

    WorldDevelopment::VillageJobs occupied{};
    int members = 0;
    for (size_t i = 0; i < animals.size(); ++i)
    {
        if (animals[i].vitality > 0 && !animals[i].visitingBase && ResidentSettlement(i) == &village)
        {
            occupied[static_cast<size_t>(ResidentProfessionAt(i))]++;
            ++members;
        }
    }

    const int previousMaximum = ResidentMaxVitality(index);
    candidate.recruitmentOriginHouse = candidate.house;
    candidate.recruitedHouse = village.firstHouse + members % village.houseCount;
    candidate.recruitedRank = WorldDevelopment::VillageRecruitRank(candidate.growth.Level(), occupied);
    candidate.house = candidate.recruitedHouse;
    candidate.vitality = WorldDevelopment::AdjustResidentHealth(
        candidate.vitality, previousMaximum, ResidentMaxVitality(index));
    candidate.encounter = ResidentEncounter::None;
    candidate.threatId.clear();
    candidate.dailyRoute.clear();
    candidate.returnRoute.clear();
    candidate.forage = {};
    candidate.facilityRest = {};
    candidate.expedition = {};
    candidate.hasWanderGoal = false;
    auto& resident = residents[index];
    resident.home = resident.position = houses[candidate.house].position + houseApproachOffset;
    candidate.activityOrigin = resident.home;
    if (auto* actor = world.scene.Find("resident/" + std::to_string(index)))
    {
        world.scene.SetWorldPosition(actor->Id(), resident.home);
    }
    village.funds.savedGold -= price;
    return true;
}

void FirstLevel::RecruitForVillageVacancies(World& world, float dt)
{
    if (!settlementsEnabled || baseTutorial.stage != BaseTutorialStage::Complete)
    {
        return;
    }
    vacancyRecruitmentScan -= dt;
    if (vacancyRecruitmentScan > 0.f)
    {
        return;
    }
    vacancyRecruitmentScan = 2.f;
    for (auto& village : settlements)
    {
        if (village.mayor < 0 || village.mayor == dialogueResident ||
            animals[village.mayor].vitality <= 0 || animals[village.mayor].visitingBase)
        {
            continue;
        }
        int vacancies = 0;
        int living = 0;
        size_t emergencySlot = animals.size();
        for (size_t i = 0; i < animals.size(); ++i)
        {
            const auto& animal = animals[i];
            if (animal.hasHabitat && !animal.visitingBase && ResidentSettlement(i) == &village)
            {
                living += animal.vitality > 0;
                if (animal.recruitedRank < 0 && animal.vitality <= 0 && animal.successorAt >= 0.)
                {
                    ++vacancies;
                    emergencySlot = i;
                }
                else if (animal.recruitedRank >= 0 && animal.vitality > 0)
                {
                    --vacancies;
                }
            }
        }
        const bool emergencyDue = village.EmergencyRecruitDue(
            living, world.elapsed, TimeWeatherManager::Instance().Settings().secondsPerDay);
        if (vacancies > 0)
        {
            const int recruit = FindCentralVillageRecruit(village, true);
            if (recruit >= 0 && RecruitCentralHunter(world, village, static_cast<size_t>(recruit)))
            {
                RecordMonitorEvent("settlement", "이장", std::string("전투 결원 충원 · ") + residents[recruit].name +
                    " · " + WorldDevelopment::ProfessionName(ResidentProfessionAt(recruit)));
                if (++living > 2)
                {
                    village.lowPopulationSince = -1.;
                }
            }
            else if (emergencyDue && emergencySlot < animals.size())
            {
                SpawnResidentSuccessor(emergencySlot);
                village.lowPopulationSince = living < 2 ? world.elapsed : -1.;
                RecordMonitorEvent("settlement", village.Name(), "긴급 증원 · Lv.1 이주 주민 합류");
            }
        }
    }
    const auto& busyResident = residentTrade.actor.empty() ? dialogueVisitor : residentTrade.actor;
    const auto recruitment = infiniteWorld.RecruitForVillageVacancy(world.scene, busyResident);
    if (recruitment == InfiniteWorldManager::VillageRecruitment::Hunter)
    {
        RecordMonitorEvent("settlement", "외곽 마을 이장", "전투 결원 충원 · 떠돌이 사냥꾼 영입");
    }
    else if (recruitment == InfiniteWorldManager::VillageRecruitment::Emergency)
    {
        RecordMonitorEvent("settlement", "외곽 마을 이장", "긴급 증원 · Lv.1 이주 주민 합류");
    }
}

bool FirstLevel::BeginMayorRecruitment()
{
    centralRecruitCandidate = -1;
    streamRecruitCandidate.clear();
    if (intro.Active())
    {
        return false;
    }
    if (dialogueResident >= 0)
    {
        const auto& mayor = animals[dialogueResident];
        const auto* village = ResidentSettlement(dialogueResident);
        if (!village || village->mayor != dialogueResident || mayor.visitingBase)
        {
            return false;
        }
        centralRecruitCandidate = FindCentralVillageRecruit(*village, false);
        if (centralRecruitCandidate < 0)
        {
            return false;
        }
    }
    else
    {
        const auto* mayor = infiniteWorld.FindHuman(dialogueVisitor);
        if (!mayor)
        {
            return false;
        }
        streamRecruitCandidate = infiniteWorld.FindVillageRecruit(*mayor);
        if (streamRecruitCandidate.empty())
        {
            return false;
        }
    }
    dialogueLine = RecruitmentDialogueLine;
    return true;
}

void FirstLevel::ResolveMayorRecruitment(World& world, bool accepted)
{
    Vec3 anchor;
    const bool inRange = ResidentDialogueAnchor(world, anchor);
    bool hired = false;
    if (accepted && inRange && dialogueResident >= 0 && centralRecruitCandidate >= 0)
    {
        const auto* assigned = ResidentSettlement(dialogueResident);
        if (assigned && assigned->mayor == dialogueResident)
        {
            hired = RecruitCentralHunter(world, settlements[assigned - settlements.data()],
                                        static_cast<size_t>(centralRecruitCandidate));
        }
    }
    else if (accepted && inRange)
    {
        const auto* mayor = infiniteWorld.FindHuman(dialogueVisitor);
        if (mayor)
        {
            hired = infiniteWorld.RecruitHunter(*mayor, streamRecruitCandidate, world.scene);
        }
    }
    if (hired)
    {
        RecordMonitorEvent("settlement", "이장", "같은 종 떠돌이 사냥꾼 영입 · 마을 금화 사용");
    }
    Notify(hired ? "떠돌이 사냥꾼이 마을 주민으로 합류했습니다."
                 : accepted ? "영입할 수 없습니다. 마을 금화와 후보 상태를 확인하세요." : "이번 영입은 보류했습니다.");
    centralRecruitCandidate = -1;
    streamRecruitCandidate.clear();
    dialogueResident = -1;
    dialogueVisitor.clear();
    dialogueLine = 0;
}

std::string FirstLevel::ResidentDialogueText() const
{
    if (!residentTrade.actor.empty())
    {
        const int price = residentTrade.Price();
        const auto sale = intro.Active() || price <= 0 ? std::string("판매 불가")
                        : "1 판매 +" + std::to_string(price) + "코인";
        return "선물이야? 판매야?  ·  " + sale + "  /  2 선물  /  Esc 취소";
    }
    if (ResidentInvitationPending())
    {
        return "너희 거점 마을에 놀러 가도 될까?  [1] 수락  [2] 거절";
    }
    if (dialogueLine == RecruitmentDialogueLine)
    {
        const auto* hunter = infiniteWorld.FindHuman(streamRecruitCandidate);
        const auto level = centralRecruitCandidate >= 0 ? animals[centralRecruitCandidate].growth.Level() :
                           hunter ? hunter->growth.Level() : 1;
        return "같은 종 떠돌이 사냥꾼 Lv." + std::to_string(level) + "을 영입할까? 마을 금화 " +
               std::to_string(WorldDevelopment::HunterRecruitmentPrice(level)) + "G · [1] 영입 [2] 보류";
    }
    if (dialogueLine == 3)
    {
        return rewardDialogue;
    }
    const auto& weather = TimeWeatherManager::Instance().State();
    auto profession = WorldDevelopment::ResidentProfession::None;
    if (!intro.Active())
    {
        if (dialogueResident >= 0)
        {
            profession = ResidentProfessionAt(dialogueResident);
        }
        else if (const auto* visitor = infiniteWorld.FindHuman(dialogueVisitor))
        {
            profession = InfiniteWorldManager::VillageProfession(*visitor);
        }
    }
    const char* line = ProfessionDialogue(profession, weather.dayOfYear, dialogueLine);
    if (dialogueLine == 0)
    {
        if (dialogueResident >= 0)
        {
            if (weather.raining)
            {
                return "비가 꽤 세네. 우산이 필요하겠어!";
            }
            if (weather.weather == SeasonalWeather::Snow)
            {
                return "눈이 계속 내리네. 손이 시려워!";
            }
        }
        if (line)
        {
            return line;
        }
        return dialogueResident >= 0 ? residents[dialogueResident].line : "안녕! 이 길에서 만나다니 반가워.";
    }
    if (dialogueLine == 1 && dialogueResident >= 0)
    {
        const auto& animal = animals[dialogueResident];
        if (animal.encounter == ResidentEncounter::Recovering)
        {
            return "몬스터한테 한 방 맞았어. 조금 쉬고 나면 다시 내 일을 하러 갈 거야.";
        }
        if (animal.lastEncounterDay >= 0 && animal.playerHelped)
        {
            return "지난번에 몬스터를 막아 줘서 고마워. 덕분에 하던 일을 계속할 수 있었어.";
        }
        if (animal.lastEncounterDay == static_cast<int>(weather.dayOfYear))
        {
            return "오늘 근처에서 몬스터를 만났어. 그쪽 길을 지날 땐 조심해.";
        }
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
        if (line)
        {
            return line;
        }
        if (animal.dailyPhase == ResidentDailyPhase::Work || animal.dailyPhase == ResidentDailyPhase::Errand)
        {
            Vec3 lantern;
            if (dialogueResident == static_cast<int>(RenResident) && ResidentLantern(lantern))
            {
                return "오늘도 브루노가 손질한 등불이 켜졌어. 덕분에 밤길을 살피기 한결 편해.";
            }
            return std::string("오늘 내 일과는 ") + ResidentDailyActivity(dialogueResident) + "야. 네 하루는 어때?";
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
    if (line)
    {
        return line;
    }
    return dialogueLine == 1 ? "어떤 곳을 둘러보고 있었어?" : "이야기 나눠서 즐거웠어. 또 만나자!";
}

bool FirstLevel::ResidentDialogueAnchor(const World& world, Vec3& anchor) const
{
    if (!residentTrade.actor.empty())
    {
        const auto* actor = world.scene.Find(residentTrade.actor);
        if (!actor || !world.ActorActive(residentTrade.actor))
        {
            return false;
        }
        const float height = residentTrade.resident >= 0 ? 3.45f * animals[residentTrade.resident].appearance.size
                                                         : 3.35f;
        anchor = world.scene.WorldPosition(actor->Id()) + Vec3{0, height, 0};
        return true;
    }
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
    if (!residentTrade.actor.empty())
    {
        return true;
    }
    Vec3 anchor;
    if (!ResidentDialogueAnchor(world, anchor))
    {
        dialogueResident = -1;
        dialogueVisitor.clear();
        return false;
    }
    if (ResidentInvitationPending() || dialogueLine == RecruitmentDialogueLine)
    {
        return true;
    }
    if (dialogueLine == 3)
    {
        rewardDialogue.clear();
        if (BeginMayorRecruitment())
        {
            return true;
        }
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
        if (rewardDialogue.empty() && !BeginMayorRecruitment())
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
        TalkToStreamResident(world, dialogueVisitor);
        if (!BeginMayorRecruitment())
        {
            dialogueVisitor.clear();
        }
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
    if (craftingOpen || baseShopOpen || openStorage || !openVillageChest.empty() || notebookOpen || dragSlot >= 0 ||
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
    const float distance = Distance(player, facility.position);
    if (!inventory.Equipped(tool) || distance > 3.2f ||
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
    if (action == NeckAction::Attack && staffStrike == world.neckAction.StrikeId())
    {
        constexpr float reach = 3.55f;
        const float yaw = world.neckAction.Facing();
        const Vec3 forward{std::sin(yaw), 0, std::cos(yaw)};
        ResolveCraftedDamage(world, world.player, reach, stats.Attack(), staffStrike,
                            InfiniteWorldManager::OutsideVillageMap(world.player), [&](Vec3 target)
        {
            const Vec3 offset = target - world.player;
            return offset.x * forward.x + offset.z * forward.z >= Distance(offset, {}) * .45f &&
                   ClearSegment(world.player, target);
        });
        return;
    }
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
            for (auto& animal : animals)
            {
                if (animal.threatId == enemy->id)
                {
                    animal.playerHelped = true;
                }
            }
            if (enemy->health == 0 && enemy->role == HumanRole::Hunter)
            {
                if (enemy->debugBoss)
                {
                    Notify("[F5] 테스트 몬스터 처치");
                }
                else
                {
                    AwardPlayerGrowth(30, "몬스터 처치");
                    DropMonsterReward(*enemy);
                    Notify("몬스터 처치 · R로 전리품 줍기");
                }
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
            AwardPlayerGrowth(10, "탐사지역 자원 채집");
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
            AwardPlayerGrowth(10, "자원 채집");
            resource.ScheduleGrassRegrowth(world.elapsed);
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

bool FirstLevel::StartCraftedAttack(World& world, Vec3 target)
{
    const auto item = inventory.Tool();
    if (!IsCraftedWeapon(item) || world.neckAction.Busy())
    {
        return false;
    }
    const Vec3 aim{target.x - world.player.x, 0, target.z - world.player.z};
    const float distance = Distance(aim, {});
    const float facing = distance > .01f ? std::atan2(aim.x, aim.z) : world.yaw;
    if (item == ResourceItem::Staff)
    {
        if (!world.neckAction.Start(NeckAction::Attack, facing, {}, 1.5f))
        {
            return false;
        }
        staffStrike = world.neckAction.StrikeId();
        world.yaw = facing;
        return true;
    }

    auto& shot = item == ResourceItem::BananaBoomerang ? boomerang : coconutBomb;
    if (shot.active)
    {
        Notify(item == ResourceItem::BananaBoomerang ? "부메랑이 돌아오는 중입니다." : "던진 폭탄이 날아가는 중입니다.");
        return false;
    }
    if (item == ResourceItem::CoconutBomb &&
        !inventory.RemoveOne(inventory.PlayerLayout() ? Inventory::EquipmentIndex(0) : inventory.SelectedIndex()))
    {
        return false;
    }

    world.yaw = facing;
    shot = {};
    shot.origin = shot.position = world.player + Vec3{0, 1.15f, 0};
    shot.direction = {std::sin(facing), 0, std::cos(facing)};
    shot.distance = item == ResourceItem::BananaBoomerang ? 9.f :
                    distance > .01f ? std::max(1.5f, std::min(distance, 8.f)) : 5.f;
    shot.strike = nextProjectileStrike++;
    shot.wilderness = InfiniteWorldManager::OutsideVillageMap(world.player);
    shot.active = true;
    return true;
}

void FirstLevel::ResolveCraftedDamage(World& world, Vec3 center, float radius, int damage, std::uint64_t strike,
                                       bool wilderness, const std::function<bool(Vec3)>& inShape,
                                       std::vector<std::string>* hits)
{
    const auto canHit = [&](const std::string& id, Vec3 point)
    {
        point.y = 0.f;
        if (Distance(point, center) > radius || !world.ActorActive(id) ||
            (hits && std::find(hits->begin(), hits->end(), id) != hits->end()) || !inShape(point))
        {
            return false;
        }
        if (hits)
        {
            hits->push_back(id);
        }
        Profiler::Add(PerfCounter::NeckHits);
        return true;
    };
    for (size_t i = 0; i < enemies.size(); ++i)
    {
        auto& enemy = enemies[i];
        if (enemy.health <= 0 || !canHit("monster/" + std::to_string(i), enemy.actor.position))
        {
            continue;
        }
        enemy.health = std::max(0, enemy.health - std::max(1, damage - enemy.level));
        enemy.attackCooldown = 0.f;
        enemy.hitFlash = HumanNPC::HitStunSeconds / MonsterActionScale(MonsterCombatGrowth(enemy.level));
        if (enemy.health == 0)
        {
            DefeatLevelEnemy(enemy);
        }
    }
    if (wilderness)
    {
        const auto first = InfiniteWorldManager::Coordinate(center - Vec3{radius, 0, radius});
        const auto last = InfiniteWorldManager::Coordinate(center + Vec3{radius, 0, radius});
        const auto& chunks = infiniteWorld.Chunks();
        for (int z = first.z; z <= last.z; ++z)
        {
            for (int x = first.x; x <= last.x; ++x)
            {
                const auto chunk = chunks.find({x, z});
                if (chunk == chunks.end())
                {
                    continue;
                }
                for (const auto& enemy : chunk->second.humans)
                {
                    if (enemy.role != HumanRole::Hunter || enemy.health <= 0 || !canHit(enemy.id, enemy.position))
                    {
                        continue;
                    }
                    for (auto& animal : animals)
                    {
                        if (animal.threatId == enemy.id)
                        {
                            animal.playerHelped = true;
                        }
                    }
                    if (infiniteWorld.DamageMonster(enemy.id, damage, world.scene))
                    {
                        AwardPlayerGrowth(30, "몬스터 처치");
                        DropMonsterReward(enemy);
                    }
                }
            }
        }
    }
#ifndef NDEBUG
    if (const auto* arena = infiniteWorld.DebugBossChunk())
    {
        for (const auto& enemy : arena->humans)
        {
            if (enemy.health > 0 && canHit(enemy.id, enemy.position))
            {
                infiniteWorld.DamageMonster(enemy.id, damage, world.scene);
            }
        }
    }
#endif

}

void FirstLevel::UpdateCraftedWeapons(World& world, float dt)
{
    CpuScope scope(CpuMetric::Combat);
    bombFlash = std::max(0.f, bombFlash - dt);
    if (boomerang.active)
    {
        auto& shot = boomerang;
        const Vec3 catchPoint = world.player + Vec3{0, 1.15f, 0};
        const Vec3 offset = shot.returning ? catchPoint - shot.position : shot.direction * shot.distance;
        const float distance = Distance(offset, {});
        const float stride = std::min(distance, dt * (shot.returning ? 18.f : 14.f));
        const Vec3 before{shot.position.x, 0, shot.position.z};
        shot.position = shot.position + offset * (stride / std::max(.001f, distance));
        const Vec3 segment{shot.position.x - before.x, 0, shot.position.z - before.z};
        const float lengthSquared = segment.x * segment.x + segment.z * segment.z;
        ResolveCraftedDamage(world, before, stride + .95f, std::max(1, stats.Attack() * 3 / 4), shot.strike,
                             shot.wilderness, [&](Vec3 point)
        {
            const Vec3 delta = point - before;
            const float projection = (delta.x * segment.x + delta.z * segment.z) / std::max(.0001f, lengthSquared);
            const Vec3 contact = before + segment * std::max(0.f, std::min(1.f, projection));
            return Distance(point, contact) <= .95f;
        }, &shot.hits);
        if (shot.returning)
        {
            if (distance <= stride + .1f)
            {
                shot = {};
            }
        }
        else
        {
            shot.distance -= stride;
            shot.returning = shot.distance <= .001f;
        }
    }
    if (coconutBomb.active)
    {
        auto& shot = coconutBomb;
        shot.elapsed += dt;
        constexpr float flightSeconds = .65f;
        const float progress = std::min(1.f, shot.elapsed / flightSeconds);
        shot.position = shot.origin + shot.direction * (shot.distance * progress);
        shot.position.y = (1.f - progress) * (1.15f + progress * 6.f);
        if (progress >= 1.f)
        {
            bombImpact = shot.position;
            bombFlash = .32f;
            ResolveCraftedDamage(world, bombImpact, 3.6f, stats.Attack() * 2, shot.strike,
                                 shot.wilderness, [](Vec3) { return true; });
            shot = {};
        }
    }
}

void FirstLevel::Attack(World& world, Vec3 head)
{
    CpuScope scope(CpuMetric::Combat);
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
        enemy.hitFlash = HumanNPC::HitStunSeconds / MonsterActionScale(MonsterCombatGrowth(enemy.level));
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
    AwardPlayerGrowth(30, "몬스터 처치");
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

void FirstLevel::DropMonsterReward(const HumanNPC& monster)
{
    if (!monster.bossMinion)
    {
        DropMonsterReward(monster.species, monster.position, monster.seasonalBoss);
    }
}

void FirstLevel::DropMonsterReward(MonsterSpecies species, Vec3 position, bool seasonalBoss)
{
    const auto item = seasonalBoss
        ? (species == MonsterSpecies::Bee ? ResourceItem::QueenWax : ResourceItem::Antidote)
        : (species == MonsterSpecies::Bee ? ResourceItem::HoneyDrop
           : species == MonsterSpecies::Scorpion ? ResourceItem::VenomSac : ResourceItem::PillbugShell);
    LootBag drop;
    drop.instance = nextLootInstance++;
    drop.position = {position.x, 0, position.z};
    drop.gold = drop.potions = drop.charms = 0;
    drop.harvestDrop = true;
    drop.remainingTime = 0;
    drop.contents.Add(item, 1);
    loot.push_back(std::move(drop));
    const char* name = seasonalBoss ? (species == MonsterSpecies::Bee ? "여왕 말벌" : "대왕 전갈")
                                    : MonsterName(species);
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
    boomerang = {};
    coconutBomb = {};
    bombFlash = 0.f;
    dialogueVisitor.clear();
    CpuScope scope(CpuMetric::Interaction);
    stats.health = 0;
    residentTrade = {};
    playerVenom = {};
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
    openVillageChest.clear();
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

void FirstLevel::SeedLooseSupplies()
{
    std::mt19937 random(seed ^ 0x832d12u);
    for (int cell = 0; cell < CellCount; ++cell)
    {
        if (cells[cell] != 0 || random() % 1000 >= 12)
        {
            continue;
        }
        const auto position = CellCenter(cell);
        if (Distance(position, {}) < 10.f ||
            std::any_of(resources.begin(), resources.end(), [&](const auto& resource)
            {
                return Distance(position, resource.position) < 2.5f;
            }) ||
            std::any_of(houses.begin(), houses.end(), [&](const auto& house)
            {
                return Distance(position, house.position) < 3.5f;
            }) ||
            std::any_of(settlements.begin(), settlements.end(), [&](const auto& village)
            {
                return Distance(position, village.plaza) < 3.5f ||
                    std::any_of(village.props.begin(), village.props.end(), [&](const auto& prop)
                    {
                        return Distance(position, prop.position) < 2.f;
                    });
            }))
        {
            continue;
        }
        LootBag bag;
        bag.instance = nextLootInstance++;
        bag.position = position;
        bag.gold = bag.potions = bag.charms = 0;
        bag.remainingTime = 0.f;
        bag.harvestDrop = true;
        bag.residentPickup = true;
        bag.contents.Add(random() % 2 ? ResourceItem::Wood : ResourceItem::Stone, 1);
        loot.push_back(std::move(bag));
    }
}

bool FirstLevel::ResidentDroppedSupply(World& world, Vec3 position, Vec3 home, Vec3& target, ResourceItem& item)
{
    float best = 8.f;
    LootBag* selected = nullptr;
    ResourceItem selectedItem = ResourceItem::Count;
    item = ResourceItem::Count;
    for (auto& bag : loot)
    {
        const float distance = Distance(position, bag.position);
        if ((!bag.residentPickup && !bag.harvestDrop) || bag.showDeathMarker || distance >= best ||
            Distance(home, bag.position) > 24.f || InBaseCamp(bag.position))
        {
            continue;
        }
        for (int slot = 0; slot < Inventory::Capacity; ++slot)
        {
            const auto& drop = bag.contents.At(slot);
            if (drop.count > 0 && (bag.residentPickup || drop.item == ResourceItem::Wood ||
                                   drop.item == ResourceItem::Stone) &&
                ClearSegment(position, bag.position))
            {
                selected = &bag;
                selectedItem = drop.item;
                best = distance;
                break;
            }
        }
    }
    if (!selected)
    {
        return false;
    }
    target = selected->position;
    if (best <= 1.1f && selected->contents.Remove(selectedItem, 1))
    {
        item = selectedItem;
        if (selected->Empty())
        {
            if (auto* actor = world.scene.Find("loot/" + std::to_string(selected->instance)))
            {
                actor->SetActive(false);
            }
        }
    }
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
    if (!nearby && !InBaseCamp(world.player))
    {
        ResourceItem loose = ResourceItem::Count;
        if (infiniteWorld.PickUpLooseSupply(world.player, inventory, world.scene, loose, pickupPoint))
        {
            nearby = harvestDrop = true;
            recovered = loose != ResourceItem::Count;
            remaining = !recovered;
            closestPickup = Distance(world.player, pickupPoint);
            if (recovered)
            {
                RecordBaseTutorialHarvest(loose, pickupPoint);
                AwardPlayerGrowth(2, "바닥 자원 줍기");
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
    int recoveryRoutes = 2;
    for (auto& enemy : enemies)
    {
        enemy.beeDeathRemaining = std::max(0.f, enemy.beeDeathRemaining - dt);
        if (!world.ActorActive("monster/" + std::to_string(enemyIndex++)))
            continue;
        enemy.hitFlash = std::max(0.f, enemy.hitFlash - dt);
        const float combatGrowth = MonsterCombatGrowth(enemy.level);
        const float previousCooldown = enemy.attackCooldown;
        const float attackTime = dt * MonsterAttackRate(MonsterSpecies::Bee, combatGrowth);
        enemy.attackCooldown = std::max(0.f, enemy.attackCooldown - attackTime);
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
        const bool chase = distance < 15.f * MonsterPursuitScale(combatGrowth) &&
                           playerCell >= 0 && layers[playerCell] != WorldLayer::Village;
        const Vec3 goal = chase ? world.player : enemy.actor.home;
        const Vec3 beforeMove = enemy.actor.position;
        const bool needsMovement = previousCooldown <= HumanNPC::BeeRecoveryEnd &&
                                   (!chase || distance > 1.5f) && Distance(goal, beforeMove) > .15f;
        enemy.routeTimer -= dt;
        if (needsMovement && enemy.moveStall >= InfiniteWorldManager::MovementStallSeconds && recoveryRoutes > 0)
        {
            --recoveryRoutes;
            Profiler::Add(PerfCounter::HumanRoutes);
            const auto canWalk = [&](Vec3 point)
            {
                const int cell = CellIndex(point);
                return cell >= 0 && layers[cell] != WorldLayer::Village && CanWalk(point);
            };
            if (!CanWalk(enemy.actor.position))
            {
                enemy.actor.position = InfiniteWorldManager::CollisionEscape(enemy.actor.position, canWalk);
            }
            enemy.nextWaypoint = InfiniteWorldManager::NextStep(enemy.actor.position, goal, canWalk);
            if (Distance(enemy.actor.position, enemy.nextWaypoint) <= .15f)
            {
                enemy.nextWaypoint = InfiniteWorldManager::LocalDetour(enemy.actor.position, goal, canWalk);
            }
            enemy.moveStall = 0.f;
            enemy.routeTimer = .9f;
        }
        else if (enemy.routeTimer <= 0 || Distance(enemy.actor.position, enemy.nextWaypoint) < .12f)
        {
            enemy.nextWaypoint = NextStep(enemy.actor.position, goal);
            enemy.routeTimer = .4f;
        }

        if (needsMovement)
        {
            Vec3 direction = enemy.nextWaypoint - enemy.actor.position;
            float length = Distance(direction, {});
            if (length > .001f)
            {
                const float travel = enemy.actor.speed * MonsterMovementScale(combatGrowth) * dt;
                const Vec3 next = enemy.actor.position + direction * (std::min(length, travel) / length);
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

        enemy.moveStall = needsMovement && Distance(beforeMove, enemy.actor.position) <= .001f
            ? enemy.moveStall + dt : 0.f;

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
    if (!StoreOverflow(std::move(contents), target))
    {
        return false;
    }
    loot.back().residentPickup = true;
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
    if (!overUI && !TryStartResidentTrade(world, source, input.cursorWorld))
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
        if (!inside(InventoryUILayout::CatalogLeft, InventoryUILayout::CatalogTop,
                    InventoryUILayout::CatalogWidth, InventoryUILayout::CatalogHeight))
        {
            baseShopOpen = false;
        }
        else if (buyAt(InventoryUILayout::ShopExpandTop))
        {
            const int price = BaseExpansionPrice();
            if (price == 0)
            {
                Notify("거점이 최대 크기로 확장되었습니다.");
            }
            else if (stats.gold < price)
            {
                Notify("코인이 부족합니다.");
            }
            else
            {
                stats.gold -= price;
                ++baseExpansion;
                itemMadeSoundPending = true;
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
                if (WorldDevelopment::BuyDecor(inventory, item.kit, item.price, stats.gold))
                {
                    itemMadeSoundPending = true;
                    Notify("구매 완료 · 인벤토리에서 선택한 뒤 바닥에 설치하세요.");
                }
                else
                {
                    Notify(stats.gold < item.price ? "코인이 부족합니다." : "가방에 빈 칸을 만든 뒤 다시 구매하세요.");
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
    if (!openVillageChest.empty())
    {
        const auto* economy = VillageChestContents(world.player);
        if (!economy || input.pressed[27] || input.pressed['r'] || input.pressed['c'] || input.pressed['\t'] ||
            (input.moveClicked && !InventoryUILayout::Contains(input.clickUIX, input.clickUIY, StorageUILayout::Left,
                                               StorageUILayout::Top, StorageUILayout::Width, StorageUILayout::Height)))
        {
            openVillageChest.clear();
            input.Consume();
            return;
        }
        const auto types = static_cast<size_t>(std::count_if(economy->stock.begin(), economy->stock.end(),
                                                            [](int amount) { return amount > 0; }));
        const auto lastPage = types > 0 ? (types - 1) / VillageChestPageSize : 0;
        villageChestPage = std::min(villageChestPage, lastPage);
        if (input.pressed['1'] && villageChestPage > 0)
        {
            --villageChestPage;
        }
        if (input.pressed['2'] && villageChestPage < lastPage)
        {
            ++villageChestPage;
        }
        input.Consume();
        return;
    }
    placementPreviewVisible = false;
    if (!residentTrade.actor.empty())
    {
        HandleResidentTrade(world, input);
        return;
    }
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

    if (dialogueLine == RecruitmentDialogueLine && (dialogueResident >= 0 || !dialogueVisitor.empty()) &&
        (input.pressed['1'] || input.pressed['2'] || input.pressed[27]))
    {
        ResolveMayorRecruitment(world, input.pressed['1'] && !input.pressed[27]);
        input.Consume();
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
    if (!residentTrade.actor.empty())
    {
        input.Clear();
        return;
    }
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
                const int gain = TalkToStreamResident(world, humanInteractionTarget);
                if (intro.stage == 6 && gain > 0)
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
        if (item == ResourceItem::Torch || item == ResourceItem::ResinTorch || item == ResourceItem::WaxTorch)
        {
            world.neckAction.Reset();
            Notify(baseTutorial.stage == BaseTutorialStage::NightExploration &&
                           inventory.Equipped(ResourceItem::Torch)
                       ? "횃불 장착 · 첫 탐사를 마칠 때까지 연료가 유지됩니다."
                       : "꼬리로 횃불 들기 · 장착 중 연료 소모 / 횃불 칸을 다시 눌러 해제하세요.");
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
            const bool restoreSettlements = settlementsEnabled;
            baseCampEnabled = false;
            Generate(seed + 1u);
            craftingOpen = false;
            inventoryPage = 0;
            Enter(world);
            if (restoreSettlements)
            {
                EnableSettlements();
            }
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
        Notify("횃불을 받았습니다. 바닥 문을 지나 첫 야간 탐사를 시작하세요.");
    }
    infiniteWorld.SetTutorialGuidance(!intro.survivalMode && intro.Active());
    world.time += dt;
    world.elapsed += dt;
    for (size_t i = 0; i < resources.size(); ++i)
    {
        auto& resource = resources[i];
        if (resource.RefreshGrass(world.elapsed))
        {
            if (auto* actor = world.scene.Find("resource/" + std::to_string(i)))
            {
                actor->SetActive(true);
            }
        }
        resource.RefreshFruit(world.elapsed);
        resource.RefreshNocturnal();
    }
    infiniteWorld.RefreshFruit(world.elapsed, world.scene);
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
        const bool tutorialTorch = baseTutorial.stage == BaseTutorialStage::NightExploration &&
                                   inventory.Equipped(ResourceItem::Torch);
        if (stats.health > 0 && deathTimer <= 0 && !tutorialTorch)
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
        const auto withinHeat = [&](Vec3 fire)
        {
            const Vec3 offset = world.player - fire;
            const float distance = Distance(world.player, fire);
            return distance <= 3.2f &&
                   ClearSegment(world.player, fire + offset * (1.8f / std::max(1.8f, distance)));
        };
        for (const auto& village : settlements)
        {
            if (village.funds.fundedProjects >= WorldDevelopment::VillagePlazaFireStage &&
                withinHeat(village.PlazaFire()))
            {
                return true;
            }
        }
        for (const auto& entry : infiniteWorld.Chunks())
        {
            const auto* economy = infiniteWorld.VillageEconomyAt(entry.first);
            if (economy && std::any_of(entry.second.village.props.begin(), entry.second.village.props.end(),
                [&](const auto& prop)
                {
                    return prop.kind == StreamVillage::Facility::Fire &&
                           prop.Active(economy->funds.fundedProjects) && withinHeat(prop.position);
                }))
            {
                return true;
            }
        }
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
    const bool preparingFirstMeal =
        baseTutorial.stage == BaseTutorialStage::Tools || baseTutorial.stage == BaseTutorialStage::Meal;
    const int thermalDamage = preparingFirstMeal ? 0 :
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
    if (stats.health > 0 && !seat.facility && !world.journal && humanInteractionTarget.empty() && openVillageChest.empty())
    {
        MovePlayer(world, input, dt);
        if (world.moving)
        {
            pickupVisual = 0;
            giftExchange.remaining = 0.f;
        }
    }
    int hungerDamage = 0;
    if (!intro.Active() && !preparingFirstMeal)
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
    infiniteWorld.AdvanceBossEntrances(dt);
    UpdateCraftedWeapons(world, dt);
    UpdateResidents(world, dt);
    if (stats.health <= 0)
    {
        BeginDeath(world);
        input.Consume();
        return;
    }
    std::vector<ResidentCombatTarget> residentTargets;
    for (size_t i = 0; i < animals.size(); ++i)
    {
        const auto& animal = animals[i];
        if (!intro.Active() && animal.vitality > 0 && !animal.visitingBase &&
            animal.encounter != ResidentEncounter::Recovering &&
            animal.schedule == ResidentSchedule::Outdoors && dialogueResident != static_cast<int>(i) &&
            residentTrade.resident != static_cast<int>(i) &&
            world.ActorActive("resident/" + std::to_string(i)))
        {
            const auto* village = ResidentSettlement(i);
            const Vec3 position = residents[i].position;
            if (animal.villageDefense.Withdrawing(world.elapsed) ||
                (animal.villageDefense.retreating && village && village->mayor >= 0 &&
                 Distance(position, residents[village->mayor].home) <= WorldDevelopment::VillageRefugeRadius))
            {
                continue;
            }
            residentTargets.push_back({i, position,
                InsideResidentVillage(i, position) ? &animal.villageDefense : nullptr});
        }
    }
    bool poisonedByBoss = false;
    int humanDamage = infiniteWorld.UpdateHumans(dt,
                                                 world.player,
                                                 stats.health > 0 && !intro.Active(),
                                                 world.scene,
                                                 stats.HasAnimalTrait(2) ? 16.f : 20.f,
                                                 [this](MonsterSpecies species, Vec3 position)
                                                 {
                                                     AwardPlayerGrowth(30, "독 피해로 몬스터 처치");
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
                                                 }, residentTrade.actor.empty() ? dialogueVisitor : residentTrade.actor,
                                                 residentTargets,
                                                 [this, &world](size_t resident, int damage, const HumanNPC& attacker)
                                                 {
                                                     return HitResident(world, resident, damage, attacker);
                                                 },
                                                 [this](const HumanNPC& monster, WorldDevelopment::LifeEvent event)
                                                 {
                                                     const bool resident = monster.role == HumanRole::Civilian;
                                                     if (event == WorldDevelopment::LifeEvent::ResidentEquipmentUnlocked)
                                                     {
                                                         const auto level = monster.growth.Level();
                                                         RecordMonitorEvent("resident-life", "탐사지역 주민 · " + monster.id,
                                                             WorldDevelopment::ResidentEquipmentUpgrade(level - 1, level));
                                                         return;
                                                     }
                                                     const std::string activity = event == WorldDevelopment::LifeEvent::ResourceCollected
                                                         ? std::string(HarvestableObject::Name(monster.forage.item)) + " 채집"
                                                         : WorldDevelopment::LifeEventLabel(event);
                                                     RecordMonitorEvent(resident ? "resident-growth" : "monster-growth",
                                                         resident ? "탐사지역 주민 · " + monster.id :
                                                         std::string(monster.DisplayName()) + " · " + monster.id +
                                                             " #" + std::to_string(monster.spawnGeneration),
                                                         activity + " · 레벨 " +
                                                             std::to_string(monster.growth.Level()) + " · XP " +
                                                             std::to_string(monster.growth.experience));
                                                 }, &poisonedByBoss, [this](const HumanNPC& boss)
                                                 {
                                                     AwardPlayerGrowth(30, "보스 처치");
                                                     DropMonsterReward(boss);
                                                 }, [this](const HumanNPC& resident, const HumanNPC& monster, bool retaliation)
                                                 {
                                                     const char* action = retaliation ? "반격 명중 · "
                                                         : resident.forage.progress > 0.f ? "채집 중 몬스터에게 피격 · "
                                                         : resident.forage.target >= 0 ? "채집물로 이동 중 몬스터에게 피격 · "
                                                         : "몬스터에게 피격 · ";
                                                     RecordMonitorEvent("resident-life", "탐사지역 주민 · " + resident.id,
                                                                        std::string(action) + monster.id);
                                                 }, [this, &world](Vec3 position, Vec3 home, Vec3& target, ResourceItem& item)
                                                 {
                                                     return ResidentDroppedSupply(world, position, home, target, item);
                                                 });
    RecruitForVillageVacancies(world, dt);
    if (poisonedByBoss)
    {
        if (playerVenom.remaining <= 0.f)
        {
            Notify("중독되었습니다. 독 해독제로 치료할 수 있습니다.");
        }
        playerVenom.Apply();
    }
    if (playerVenom.remaining > 0.f)
    {
        stats.health = std::max(0, stats.health - playerVenom.Tick(dt));
        if (stats.health == 0)
        {
            BeginDeath(world);
            input.Consume();
            return;
        }
    }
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
            !InteractFacility(world, true) && !InspectSettlement(world.player) &&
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
