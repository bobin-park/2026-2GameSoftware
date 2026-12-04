#include "stdafx.h"
#include "GameMonitor.h"
#include "GameManager.h"
#include "FirstLevel.h"
#include "Profiler.h"
#include "TreeHarvestRewards.h"
#include <Windows.h>
#include <shellapi.h>
#include <exception>
#include <iostream>
#include <algorithm>

namespace tutorial
{
namespace
{
const char* HumanStateName(HumanState state)
{
    switch (state)
    {
    case HumanState::Wander:
        return "wandering";
    case HumanState::Chase:
        return "chasing";
    case HumanState::Return:
        return "returning";
    case HumanState::Flee:
        return "fleeing";
    }
    return "unknown";
}

const char* SpeciesName(AnimalSpecies species)
{
    switch (species)
    {
    case AnimalSpecies::Bear:
        return "곰";
    case AnimalSpecies::Rabbit:
        return "토끼";
    case AnimalSpecies::Meerkat:
        return "미어캣";
    case AnimalSpecies::Owl:
        return "올빼미";
    default:
        return nullptr;
    }
}

const char* MonsterName(MonsterSpecies species)
{
    switch (species)
    {
    case MonsterSpecies::Scorpion:
        return "전갈";
    case MonsterSpecies::Pillbug:
        return "콩벌레";
    default:
        return "벌";
    }
}

std::string ClockLabel(const TimeWeatherState& time)
{
    const int minutes = static_cast<int>(time.hour * 60);
    const auto twoDigits = [](int value)
    {
        return (value < 10 ? "0" : "") + std::to_string(value);
    };
    return std::to_string(time.dayOfYear + 1) + "일 " + twoDigits(minutes / 60) + ":" + twoDigits(minutes % 60);
}

void CollectTutorial(const FirstLevel& level, monitoring::Snapshot& snapshot)
{
    const auto& tutorial = level.baseTutorial;
    if (tutorial.stage == BaseTutorialStage::Disabled)
    {
        return;
    }

    const char* titles[] = {"첫 도구 제작", "첫 끼니", "밤 탐사와 귀환", "주민과 첫 인사"};
    const char* instructions[] = {
        "도끼와 곡괭이를 제작하고 바나나 또는 코코넛을 받습니다.",
        "거점의 목재와 돌을 채집해 모닥불을 설치하고 과일을 구워 먹습니다.",
        "밤에 탐사지역에서 자원을 하나 채집한 뒤 바닥 문으로 돌아옵니다.",
        "아침에 탐사지역 주민과 대화를 마쳐 호감도를 한 번 올립니다."};
    const unsigned stage = static_cast<unsigned>(tutorial.stage);
    const auto mark = [](bool complete) { return complete ? "완료" : "대기"; };
    const char* fruit = tutorial.fruitChoice == 1 ? "바나나" : tutorial.fruitChoice == 2 ? "코코넛" : "선택 전";
    const std::string steps[] = {
        std::string("도끼 ") + mark(tutorial.axe) + " · 곡괭이 " + mark(tutorial.pickaxe) +
            " · 과일 " + fruit,
        std::string("목재 ") + mark(tutorial.wood) + " · 돌 " + mark(tutorial.stone) +
            " · 굽기 " + mark(tutorial.roasted) + " · 섭취 " + mark(tutorial.ate),
        std::string("탐사지역 채집 ") + mark(tutorial.exploredHarvest) + " · 귀환 " + mark(stage > 3),
        std::string("대화 호감도 ") + mark(stage > 4)};
    for (unsigned index = 0; index < 4; ++index)
    {
        snapshot.storyboard.push_back({std::to_string(index + 1), titles[index], instructions[index], steps[index],
                                       stage > index + 1 ? "완료" : stage == index + 1 ? "진행 중" : "대기",
                                       "거점 시작 튜토리얼"});
    }
    const std::string state = stage > 4 ? "자유 플레이" : tutorial.ChoosingFruit() ? "과일 보상 선택 대기" : "진행 중";
    snapshot.quests.push_back({"base-tutorial", "거점 시작 튜토리얼", state,
                               std::to_string(std::min(4u, stage - 1)),
                               "도구 제작|첫 끼니|밤 탐사|첫 인사|자유 플레이",
                               stage > 4 ? "네 단계 완료" : steps[stage - 1],
                               "과일 선택 · 횃불 · 첫 호감도", "BaseTutorial", "새 게임에서 1회"});
    snapshot.gameplay.push_back({"progress", "현재 진행", stage > 4 ? state : titles[stage - 1]});
    snapshot.gameplay.push_back({"progress", "완료 조건", stage > 4 ? "네 단계 완료" : steps[stage - 1]});
}

monitoring::Snapshot Collect(const World& world, bool startMenuOpen, bool revealing)
{
    CpuScope scope(CpuMetric::MonitorCollect);
    monitoring::Snapshot snapshot;
    const auto* level = world.firstLevel.get();
    const auto& time = TimeWeatherManager::Instance().State();
    snapshot.worldId = level ? "first-level/" + std::to_string(level->seed) : "tutorial";
    snapshot.channelId = "single-player-local";
    const auto position = [](Vec3 p) { return monitoring::Position{p.x, p.y, p.z}; };
    snapshot.player.position = startMenuOpen ? monitoring::Position{} : position(world.player);
    const char* session = startMenuOpen ? "시작 화면" : revealing ? "화면 전환 중"
                          : world.paused ? "일시정지" : "플레이 중";
    snapshot.gameplay.push_back({"region", "실행 상태", session});
    const auto& manager = GameManager::Instance();
    const auto addSaveOperation = [&](const char* type, const SaveOperation& operation)
    {
        if (operation.timestampMs)
        {
            snapshot.gameplay.push_back({type, std::to_string(operation.timestampMs), operation.result});
        }
    };
    addSaveOperation("save-result", manager.LastSave());
    addSaveOperation("load-result", manager.LastLoad());
    snapshot.gameInfo = {
        {"거점과 탐사지역", "바닥 문으로 왕복하거나 거점에서 H로 탐사지역에 이동합니다.", "구현", "FirstLevel"},
        {"시작 튜토리얼", "도구 제작 → 첫 끼니 → 밤 탐사 → 주민 대화", "구현", "BaseTutorial"},
        {"야간 채집", "호수 다슬기는 밤에만 채집할 수 있으며 다음 밤에 다시 나옵니다.", "구현", "HarvestableObject"},
        {"목재와 수지", "목재 2~3개, 수지 기본 낮 35%·밤 65% 및 계절 보정", "구현", "TreeHarvestRewards"},
        {"주민 초대", "호감도 99%부터 수락·거절을 선택하고 수락한 주민은 거점에서 배회합니다.", "구현", "AnimalNPC"},
        {"생존", "포만감·체온·HP와 횃불, 기후 장비가 생존에 영향을 줍니다.", "구현", "SurvivalComponent"},
        {"저장", "지역·튜토리얼·채집·방문 주민을 복원합니다.", "구현", "SaveSystem"}};
    const auto ingredients = [](const auto& cost)
    {
        std::string description;
        for (const auto& entry : cost)
        {
            if (entry.count <= 0)
            {
                continue;
            }
            if (!description.empty())
            {
                description += " · ";
            }
            description += HarvestableObject::Name(entry.item);
            description += " ×" + std::to_string(entry.count);
        }
        return description;
    };
    constexpr const char* recipeGroups[] = {"도구", "의류", "음식", "생존"};
    for (const auto& recipe : CraftingSystem::Recipes())
    {
        if (recipe.unlock == RecipeUnlock::CookingErrandReward)
        {
            continue;
        }
        snapshot.gameInfo.push_back({HarvestableObject::Name(recipe.output), ingredients(recipe.Ingredients()),
                                     recipeGroups[static_cast<unsigned>(recipe.category)], "제작도감"});
        snapshot.gameplay.push_back({"item-icon", HarvestableObject::Name(recipe.output),
                                     std::to_string(static_cast<unsigned>(recipe.output))});
        std::string condition = recipe.needsCookingStation ? "조리대 필요" : "";
        if (recipe.requiredTool != ResourceItem::Count)
        {
            if (!condition.empty())
            {
                condition += " · ";
            }
            condition += HarvestableObject::Name(recipe.requiredTool);
            condition += " 필요";
        }
        if (!condition.empty())
        {
            snapshot.gameplay.push_back({"recipe-condition", HarvestableObject::Name(recipe.output), condition});
        }
    }
    constexpr const char* shopGroups[] = {"바닥", "울타리", "가구", "식탁·의자", "휴식 가구"};
    static_assert(std::size(shopGroups) == InventoryUILayout::ShopTabCount);
    for (int category = 0; category < InventoryUILayout::ShopTabCount; ++category)
    {
        for (const auto& offer : FirstLevel::BaseShopItems(category))
        {
            if (offer.kit != ResourceItem::Count)
            {
                snapshot.gameInfo.push_back({HarvestableObject::Name(offer.kit), ingredients(offer.cost),
                                             shopGroups[category], "거점 상점"});
                snapshot.gameplay.push_back({"item-icon", HarvestableObject::Name(offer.kit),
                                             std::to_string(static_cast<unsigned>(offer.kit))});
            }
        }
    }
    if (startMenuOpen || !level)
    {
        return snapshot;
    }

    const bool atBase = level->InBaseCamp(world.player);
    const auto& seat = level->seat;
    const bool drinking = level->consumedItem == ResourceItem::NightFlowerTea ||
                          level->consumedItem == ResourceItem::HoneyNightFlowerTea;
    const char* interactionMotion = level->consumeVisual > 0.f ? (drinking ? "마시기" : "먹기")
                                    : level->pickupVisual > 0.f ? "아이템 줍기"
                                    : level->giftExchange.remaining > 0.f ? "선물 전달·수령"
                                    : seat.facility ? "가구 착석 동작" : "—";
    snapshot.gameplay.push_back({"animation", "플레이어 상호작용", interactionMotion});
    const auto addMarker = [&](unsigned icon, Vec3 point)
    {
        if (level->InBaseCamp(point) == atBase && snapshot.mapMarkers.size() < 10000)
        {
            snapshot.mapMarkers.push_back({icon, position(point)});
        }
    };
    const auto addResource = [&](const HarvestableObject& resource)
    {
        if (!resource.AvailableToHarvest())
        {
            return;
        }
        unsigned icon = 15; // Neutral pip for resources without dedicated art.
        switch (resource.Item())
        {
        case ResourceItem::Wood: icon = 4; break;
        case ResourceItem::Stone: icon = 5; break;
        case ResourceItem::Banana: icon = 6; break;
        case ResourceItem::PlantFiber: icon = 8; break;
        case ResourceItem::Mushroom: icon = 9; break;
        case ResourceItem::Clay: icon = 10; break;
        case ResourceItem::Seaweed: icon = 11; break;
        case ResourceItem::Snail: icon = 12; break;
        case ResourceItem::Coconut: icon = 13; break;
        default: break;
        }
        addMarker(icon, resource.position);
    };
    for (const auto& facility : level->home.facilities)
    {
        if (facility.kind == FacilityKind::Campfire)
        {
            addMarker(14, facility.position);
        }
    }
    std::array<bool, FirstLevel::CellCount> fruitTreeCells{};
    for (const auto& resource : level->resources)
    {
        const int cell = level->CellIndex(resource.position);
        if (resource.KeepsTree() && cell >= 0)
        {
            fruitTreeCells[cell] = true;
        }
        addResource(resource);
    }
    if (!atBase)
    {
        for (int cell = 0; cell < FirstLevel::CellCount; ++cell)
        {
            if (level->cells[cell] != 1 || fruitTreeCells[cell])
            {
                continue;
            }
            const auto* actor = world.scene.Find("cell/" + std::to_string(cell));
            if (actor && world.scene.IsVisible(actor->Id()))
            {
                addMarker(level->IsTreeObstacle(cell) ? 4 : 5, world.scene.WorldPosition(actor->Id()));
            }
        }
        for (const auto& chunk : level->infiniteWorld.Chunks())
        {
            for (const auto& resource : chunk.second.resources)
            {
                addResource(resource.harvest);
            }
        }
    }
    const char* area = atBase ? "거점 마을" : "탐사지역";
    const auto& stats = level->stats;
    const auto& inventory = level->inventory;
    auto& player = snapshot.player;
    player.statsAvailable = true;
    player.health = stats.health;
    player.maxHealth = stats.MaxHealth();
    player.level = stats.level;
    player.attack = stats.Attack();
    player.defense = level->Defense();
    player.temperature = stats.Temperature();
    player.fullness = stats.survival.Fullness();
    snapshot.gameplay.push_back({"region", "현재 구역", area});
    snapshot.gameplay.push_back({"region", "바닥 문", !level->HasBaseCamp() ? "미설치"
                                  : level->NearTravelHatch(world.player) ? "상호작용 범위"
                                                                          : "이동 필요"});
    if (level->HasBaseCamp())
    {
        const auto side = static_cast<int>(level->CurrentBaseCampHalfSize() * 2.f);
        snapshot.gameplay.push_back({"base", "부지 크기", std::to_string(side) + " × " + std::to_string(side)});
        const auto facilities = std::count_if(level->home.facilities.begin(), level->home.facilities.end(),
                                               [&](const HomeFacility& facility)
        {
            return level->InBaseCamp(facility.position);
        });
        snapshot.gameplay.push_back({"base", "설치된 시설·장식", std::to_string(facilities) + "개"});
        const auto* cost = level->BaseExpansionCost();
        snapshot.gameplay.push_back({"base", "다음 확장", cost ? ingredients(*cost) : "최대 확장"});
        snapshot.regionMap = {true, position(level->TravelHatch(world.player)),
                              position(atBase ? FirstLevel::BaseCampCenter() : Vec3{}),
                              atBase ? level->CurrentBaseCampHalfSize() : 0.f};
        snapshot.villages.push_back({"base-camp", "거점 마을", atBase ? "현재 구역" : "이동 가능"});
    }
    snapshot.villages.push_back({"exploration", "탐사지역", atBase ? "이동 가능" : "현재 구역"});
    snapshot.gameplay.push_back({"climate", "날짜·시각", ClockLabel(time) + (time.isNight ? " · 밤" : " · 낮")});
    snapshot.gameplay.push_back({"climate", "계절·날씨", std::string(TimeWeatherManager::SeasonName(time.season)) +
                                 " · " + TimeWeatherManager::WeatherName(time.weather)});
    const auto stage = level->baseTutorial.stage;
    const char* timeMode = stage == BaseTutorialStage::NightExploration ? "튜토리얼 밤 유지"
                           : stage == BaseTutorialStage::Greeting ? "튜토리얼 아침 유지" : "정상 진행";
    snapshot.gameplay.push_back({"climate", "시간 진행", timeMode});
    snapshot.gameplay.push_back({"climate", "몬스터 공격력",
                                 std::to_string(time.isNight ? NightMonsterDamagePercent : 100) + "%"});

    CollectTutorial(*level, snapshot);
    const auto& torch = inventory.At(Inventory::EquipmentIndex(1));
    snapshot.gameplay.push_back({"survival", "꼬리 광원", inventory.HasBurningTorch()
                                     ? std::string(HarvestableObject::Name(torch.item)) + " · 내구도 " +
                                           std::to_string(torch.durability)
                                     : inventory.Equipped(ResourceItem::NightLantern) ? "야간 등불" : "광원 미장착"});
    snapshot.gameplay.push_back({"survival", "허기 상태", player.fullness <= 10 ? "달리기 제한 · 체력 감소"
                                       : player.fullness >= 97 ? "체력 회복 구간" : "보통"});
    int fires = 0;
    for (const auto& facility : level->home.facilities)
    {
        if (facility.kind == FacilityKind::Campfire && facility.fuelSeconds > 0 &&
            atBase == level->InBaseCamp(facility.position))
        {
            ++fires;
        }
    }
    snapshot.gameplay.push_back({"survival", "현재 구역의 켜진 모닥불", std::to_string(fires)});

    int snailSites = 0;
    int availableSnails = 0;
    const auto countSnail = [&](const HarvestableObject& resource)
    {
        if (resource.Item() == ResourceItem::Snail && atBase == level->InBaseCamp(resource.position))
        {
            ++snailSites;
            availableSnails += resource.AvailableToHarvest();
        }
    };
    for (const auto& resource : level->resources)
    {
        countSnail(resource);
    }
    for (const auto& chunk : level->infiniteWorld.Chunks())
    {
        for (const auto& resource : chunk.second.resources)
        {
            countSnail(resource.harvest);
        }
    }
    snapshot.gameplay.push_back({"resources", "로드된 다슬기 채집 가능 지점",
                                 std::to_string(availableSnails) + " / " + std::to_string(snailSites)});
    snapshot.gameplay.push_back({"resources", "수지 드롭 확률 · 기본 / 중앙·거점",
                                 std::to_string(TreeResinDropChance(time, false)) + "% / " +
                                     std::to_string(TreeResinDropChance(time, level->Terrain() == WorldTerrain::CampsiteOnly)) +
                                     "%"});
    snapshot.gameplay.push_back({"resources", "활성 탐험 청크", std::to_string(level->infiniteWorld.Chunks().size())});
    snapshot.gameplay.push_back({"observed", "시간대", time.isNight ? "밤" : "낮"});
    const auto cell = level->CellIndex(world.player);
    const auto& chunks = level->infiniteWorld.Chunks();
    const auto chunk = chunks.find(InfiniteWorldManager::Coordinate(world.player));
    if (!atBase && (cell >= 0 || chunk != chunks.end()))
    {
        const auto biome = cell >= 0 ? level->groundBiomes[cell] : chunk->second.biome;
        const char* terrain = biome == Biome::Forest ? "숲" : biome == Biome::Desert ? "사막" : "초원";
        snapshot.gameplay.push_back({"observed", "탐사 지형", terrain});
    }
    for (const auto item : {ResourceItem::PlantFiber, ResourceItem::Seaweed, ResourceItem::Wood,
                            ResourceItem::Banana, ResourceItem::Mushroom, ResourceItem::Twig,
                            ResourceItem::Resin, ResourceItem::Snail})
    {
        std::string weights;
        for (const auto season : {Season::Spring, Season::Summer, Season::Autumn, Season::Winter})
        {
            if (!weights.empty())
            {
                weights += '|';
            }
            weights += std::to_string(ResourceSeasonPercent(item, season)) + "%";
        }
        snapshot.gameplay.push_back({"season-reference", HarvestableObject::Name(item), weights});
        snapshot.gameplay.push_back({"season-active",
                                     std::string(HarvestableObject::Name(item)) + " 계절 가중치",
                                     std::to_string(ResourceSeasonPercent(item, time.season)) + "%"});
    }

    int invited = 0;
    int eligible = 0;
    const std::string revision = "scene/" + std::to_string(world.sceneRevision) + "/";
    for (size_t i = 0; i < level->residents.size(); ++i)
    {
        const auto& resident = level->residents[i];
        const auto& animal = level->animals[i];
        const char* species = SpeciesName(animal.species);
        if (!species || (!animal.hasHabitat && !animal.visitingBase))
        {
            continue;
        }
        const auto id = "resident/" + std::to_string(i);
        const bool active = world.scene.Find(id) && world.ActorActive(id);
        const bool pending = level->ResidentInvitationPending() && level->dialogueResident == static_cast<int>(i);
        const bool canInvite = level->HasBaseCamp() && animal.affection >= 99 && !animal.visitingBase;
        invited += animal.visitingBase;
        eligible += canInvite;
        const char* behavior = !active ? "비활동"
                               : world.paused ? "일시정지"
                               : level->dialogueResident == static_cast<int>(i) ? "대화 중"
                               : animal.running ? "비·눈을 피해 뛰는 중"
                               : animal.schedule == ResidentSchedule::Returning && !animal.visitingBase ? "귀가 중"
                               : animal.atShelter && animal.shelter == ResidentShelter::Shade ? "나무 그늘에서 쉬는 중"
                               : !animal.shelterRoute.empty() ? "날씨를 피해 이동 중"
                               : animal.furniturePause > 0.f ? "거점 가구 둘러보는 중"
                               : animal.furnitureVisit ? "거점 가구로 이동 중"
                               : animal.walking ? "이동 중" : "대기";
        const char* name = resident.name ? resident.name : species;
        const auto index = static_cast<int>(i);
        const auto& exchange = level->giftExchange;
        const char* reaction = !active ? nullptr
                               : exchange.remaining > 0.f && exchange.resident == index
                                   ? (exchange.playerReceives ? "호감도 보상 전달" : "선물 수령")
                               : level->conversationGestureRemaining > 0.f && level->speakingResident == index
                                   ? (level->dislikedGiftReaction ? "싫어함" : "기뻐함")
                               : animal.IsCold(time) ? "추워함"
                               : !time.raining && !animal.walking && animal.IsHot(time) ? "더워함 · 손부채질" : nullptr;
        if (reaction)
        {
            snapshot.gameplay.push_back({"reaction", std::string(name) + " · " + id, reaction});
        }
        const char* home = animal.visitingBase ? "거점 마을" : "탐사지역";
        snapshot.relationships.push_back({revision + id, name, species, home, std::to_string(animal.affection),
                                          behavior, std::to_string(animal.rewardStage) + "/3",
                                          level->stats.HasAnimalTrait(static_cast<unsigned>(animal.species))
                                              ? "해금" : "미해금",
                                          animal.visitingBase ? "방문 중" : pending ? "응답 대기"
                                                              : canInvite ? "초대 가능" : "미충족"});
        if (active)
        {
            snapshot.entities.push_back({revision + id, name, behavior,
                                         animal.visitingBase ? "base-camp" : "exploration",
                                         false, position(resident.position)});
        }
    }
    snapshot.gameplay.push_back({"residents", "거점 방문 주민", std::to_string(invited) + "명"});
    snapshot.gameplay.push_back({"residents", "초대 조건 충족", std::to_string(eligible) + "명"});
    snapshot.gameplay.push_back({"residents", "초대 선택", level->ResidentInvitationPending() ? "수락·거절 대기" : "—"});

    for (size_t index = 0; index < level->enemies.size(); ++index)
    {
        const auto id = "monster/" + std::to_string(index);
        const auto& enemy = level->enemies[index];
        if (enemy.health > 0 && world.scene.Find(id) && world.ActorActive(id))
        {
            snapshot.entities.push_back({revision + id, "의뢰 몬스터", world.paused ? "일시정지" : "활동",
                                         "exploration", true, position(enemy.actor.position)});
        }
    }
    for (const auto& entry : level->infiniteWorld.Chunks())
    {
        for (const auto& human : entry.second.humans)
        {
            if (human.health <= 0 || !world.ActorActive(human.id))
            {
                continue;
            }
            const bool monster = human.role == HumanRole::Hunter;
            const char* name = monster ? MonsterName(human.species)
                               : entry.second.biome == Biome::Forest ? "곰 주민"
                               : entry.second.biome == Biome::Desert ? "미어캣 주민" : "토끼 주민";
            snapshot.entities.push_back({human.id, name, world.paused ? "일시정지" : HumanStateName(human.state),
                                         "exploration", monster, position(human.position)});
        }
    }
    if (level->grizzly.Active() && world.scene.Find(GrizzlyBoss::Id(level->seed)))
    {
        snapshot.entities.push_back({GrizzlyBoss::Id(level->seed), "거대 그리즐리",
                                     level->grizzly.PatternName(), "exploration", true,
                                     position(level->grizzly.position)});
    }
    return snapshot;
}
} // namespace

void GameMonitor::Start()
{
    char setting[8]{};
    if (GetEnvironmentVariableA("SG_MONITOR", setting, sizeof(setting)) == 1 && setting[0] == '0')
    {
        return;
    }
    char executable[32768]{};
    const DWORD length = GetModuleFileNameA(nullptr, executable, sizeof(executable));
    std::string html;
    if (length > 0 && length < sizeof(executable))
    {
        const std::string path(executable, length);
        html = path.substr(0, path.find_last_of("\\/")) + "\\dashboard.html";
    }
    constexpr unsigned short port = 8765;
    const bool hostingDashboard = !html.empty() && server.Start(port, html);
    enabled = hostingDashboard;
    if (!enabled && !html.empty())
    {
        std::cerr << "[monitor] HTML/server initialization failed: " << server.LastError()
                  << "; retrying without HTML hosting.\n";
    }
    if (!enabled)
    {
        enabled = server.Start(port);
    }
    if (!enabled)
    {
        std::cerr << "[monitor] Disabled: " << server.LastError() << '\n';
        return;
    }
    nextPublish = std::chrono::steady_clock::now();
    const std::string address = "http://127.0.0.1:" + std::to_string(port) + "/";
    std::cout << "\n[monitor] Dashboard: " << address << "\n"
              << "[monitor] Token: " << server.Token() << "\n"
              << "[monitor] Use the token to reconnect manually. SG_MONITOR=0 disables monitoring.\n"
              << std::flush;
    if (hostingDashboard)
    {
        // The URL fragment is only read by the local page and is removed before polling.
        const std::string url = address + "#connect=" + server.Token();
        const std::wstring browserUrl(url.begin(), url.end());
        const auto result = ShellExecuteW(nullptr, L"open", browserUrl.c_str(), nullptr, nullptr, SW_SHOWNOACTIVATE);
        if (reinterpret_cast<INT_PTR>(result) <= 32)
        {
            std::cerr << "[monitor] Could not open the default browser. Use the dashboard address above.\n";
        }
    }
}

void GameMonitor::Update(const World& world, bool startMenuOpen, bool revealing)
{
    const auto now = std::chrono::steady_clock::now();
    if (!enabled || now < nextPublish)
    {
        return;
    }
    nextPublish = now + std::chrono::milliseconds(500);
    try
    {
        const auto snapshot = Collect(world, startMenuOpen, revealing);
        Profiler::Set(PerfCounter::MonitorEntities, snapshot.entities.size());
        CpuScope scope(CpuMetric::MonitorPublish);
        if (!server.Publish(snapshot))
        {
            Profiler::Add(PerfCounter::MonitorFailures);
            if (!failed)
            {
                std::cerr << "[monitor] Publish failed: " << server.LastError() << '\n';
            }
            failed = true;
            return;
        }
        Profiler::Add(PerfCounter::MonitorPublications);
        failed = false;
    }
    catch (const std::exception& error)
    {
        Profiler::Add(PerfCounter::MonitorFailures);
        if (!failed)
        {
            std::cerr << "[monitor] Snapshot failed: " << error.what() << '\n';
        }
        failed = true;
    }
}

void GameMonitor::Stop()
{
    enabled = false;
    server.Stop();
}
} // namespace tutorial
