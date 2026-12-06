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
#include <cmath>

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

const char* MonsterCombatState(const HumanNPC& npc, bool paused)
{
    if (paused)
    {
        return "일시정지";
    }
    if (npc.hitFlash > 0.f)
    {
        return "피격 · 경직";
    }
    if (npc.species == MonsterSpecies::Pillbug)
    {
        switch (npc.pillbug.phase)
        {
        case PillbugAttack::Phase::Curling: return "공격 준비 · 몸 말기";
        case PillbugAttack::Phase::Rolling: return "공격 · 구르기";
        case PillbugAttack::Phase::Uncurling: return "회복 · 몸 펴기";
        default: break;
        }
    }
    else if (npc.attackCooldown > 0.f)
    {
        const bool bee = npc.species == MonsterSpecies::Bee;
        const float impact = bee ? HumanNPC::BeeImpact : HumanNPC::ScorpionImpact;
        const float recovery = bee ? HumanNPC::BeeRecoveryEnd : HumanNPC::ScorpionRecoveryEnd;
        return npc.attackCooldown > impact ? "공격 준비" : npc.attackCooldown > recovery ? "공격" : "회복";
    }
    switch (npc.state)
    {
    case HumanState::Chase: return "추적";
    case HumanState::Return: return "복귀";
    case HumanState::Flee: return "도주";
    default: return "배회";
    }
}

std::string ItemStackLabel(const ItemSlot& slot)
{
    return slot.count > 0 && slot.item != ResourceItem::Count
               ? std::string(HarvestableObject::Name(slot.item)) + " ×" + std::to_string(slot.count)
               : "비어 있음";
}

std::string NutritionLabel(ConsumableEffect effect)
{
    return "체력 +" + std::to_string(effect.health) + " · 포만감 +" + std::to_string(effect.fullness);
}

void CollectFacilities(const FirstLevel& level, double elapsed, monitoring::Snapshot& snapshot)
{
    constexpr const char* names[] = {"보관함", "제작대", "텃밭", "모닥불", "건조대", "장식"};
    for (const auto& facility : level.home.facilities)
    {
        if (!level.InBaseCamp(facility.position))
        {
            continue;
        }
        std::string detail;
        const int display = facility.DisplayCapacity();
        if (display > 0 || facility.HasStorage())
        {
            const int capacity = display > 0 ? display : HomeFacility::StorageCapacity;
            int used = 0;
            for (int i = 0; i < capacity; ++i)
            {
                used += facility.storage.At(i).count > 0;
                if (display > 0)
                {
                    detail += " · " + ItemStackLabel(facility.storage.At(i));
                }
            }
            detail = std::to_string(used) + "/" + std::to_string(capacity) + "칸" + detail;
        }
        else if (facility.kind == FacilityKind::Campfire)
        {
            detail = facility.fuelSeconds > 0
                         ? "연료 " + std::to_string(static_cast<int>(std::ceil(facility.fuelSeconds))) + "초"
                         : "꺼짐";
            detail += facility.clayPot ? " · 냄비 설치됨" : " · 냄비 없음";
        }
        else if (facility.kind == FacilityKind::DryingRack || facility.kind == FacilityKind::Garden)
        {
            const auto remaining = std::max(0., facility.readyAt - elapsed);
            detail = facility.crop == ResourceItem::Count ? "비어 있음" :
                std::string(HarvestableObject::Name(facility.crop)) +
                    (remaining == 0 ? " · 회수 가능" :
                     " · 남은 게임 진행 시간 " + std::to_string(static_cast<int>(std::ceil(remaining))) + "초");
        }
        else if (facility.decoration == ResourceItem::FlowerPot)
        {
            detail = facility.flower == ResourceItem::Count ? "빈 화분" : HarvestableObject::Name(facility.flower);
        }
        else if (facility.decoration == ResourceItem::WoodenGate)
        {
            detail = facility.gateOpen ? "열림" : "닫힘";
        }
        else
        {
            continue;
        }
        const char* name = facility.decoration == ResourceItem::Count ? names[static_cast<unsigned>(facility.kind)]
                           : HarvestableObject::Name(facility.decoration);
        snapshot.gameplay.push_back({"facility-live", std::string(name) + " #" + std::to_string(facility.id), detail});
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
        {"야간 채집", "다슬기는 호수가 얼지 않은 계절의 밤에 채집할 수 있으며 다음 밤에 다시 나옵니다. 겨울에는 호수가 얼어 미역·다슬기 채집과 양동이 물 담기가 막힙니다.", "구현", "HarvestableObject"},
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
    constexpr struct
    {
        ResourceItem item;
        const char* habitat;
        const char* location;
        const char* gathering;
    } gatherables[] = {
        {ResourceItem::Wood, "숲", "목재 나무",
         "도끼로 베면 목재 2~3개가 바닥에 떨어집니다. R로 회수합니다."},
        {ResourceItem::Twig, "숲", "목재 나무의 추가 드롭",
         "나무를 베면 확률적으로 떨어집니다. R로 회수합니다."},
        {ResourceItem::Resin, "숲", "목재 나무의 추가 드롭",
         "밤에 나무를 베면 낮보다 더 잘 나옵니다. 기본 확률은 낮 35%, 밤 65%이며 계절 보정이 적용될 수 있습니다."},
        {ResourceItem::Banana, "숲", "바나나 나무의 열매",
         "열매를 하나씩 채집합니다. 봄·여름에는 재생에 3~5일, 가을에는 5~7일 걸리며 겨울에는 재생이 멈춥니다."},
        {ResourceItem::PlantFiber, "초원", "초원에 난 풀",
         "도구 없이 채집할 수 있습니다. 밧줄과 섬유 가방 등 제작에 씁니다."},
        {ResourceItem::Mushroom, "초원", "초원과 일부 호숫가",
         "도구 없이 채집할 수 있습니다. 버섯 수프 등 요리 재료입니다."},
        {ResourceItem::Carrot, "초원", "중앙 탐사지역의 초원",
         "도구 없이 뽑으며 한 포기에서 당근 1개를 얻습니다."},
        {ResourceItem::NightFlower, "초원", "밤의 초원",
         "밤에만 나타나 은은하게 빛납니다. 한 송이씩 채집하며 다음 밤에 다시 자랍니다."},
        {ResourceItem::Stone, "사막", "바위",
         "곡괭이를 장착하고 바위를 클릭해 캡니다. 내구도가 남아 있으면 여러 번 클릭해야 합니다."},
        {ResourceItem::Clay, "사막", "사막의 점토와 일부 호숫가",
         "도구 없이 채집할 수 있습니다. 점토 냄비나 타일 제작에 씁니다."},
        {ResourceItem::Coconut, "사막", "사막 오아시스의 코코넛 나무",
         "열매를 하나씩 채집합니다. 봄·여름에는 재생에 3~5일, 가을에는 5~7일 걸리며 겨울에는 재생이 멈춥니다."},
        {ResourceItem::Seaweed, "호수", "호수 안",
         "물가에서 닿는 위치의 미역을 채집합니다. 호수가 얼어 있는 겨울에는 채집할 수 없습니다."},
        {ResourceItem::Snail, "호수", "밤의 호수 안",
         "밤에만 채집할 수 있습니다. 한 지점에서 1개를 얻고 다음 밤에 다시 나옵니다. 겨울에는 결빙으로 채집할 수 없습니다."}
    };
    for (const auto& entry : gatherables)
    {
        const char* name = HarvestableObject::Name(entry.item);
        snapshot.gameInfo.push_back({name, entry.location, entry.habitat, "채집 도감"});
        snapshot.gameplay.push_back({"item-icon", name, std::to_string(static_cast<unsigned>(entry.item))});
        snapshot.gameplay.push_back({"gathering-condition", name, entry.gathering});
    }
    for (unsigned i = 0; i < static_cast<unsigned>(ResourceItem::Count); ++i)
    {
        const auto item = static_cast<ResourceItem>(i);
        const auto effect = ItemNutrition(item);
        const double shelfLife = Inventory::ShelfLifeDays(item);
        const bool edible = effect.health || effect.fullness;
        if (!edible && shelfLife == 0)
        {
            continue;
        }
        std::string detail = edible ? NutritionLabel(effect) : "요리·보존 재료";
        if (shelfLife > 0)
        {
            detail += " · 기본 보존 " + std::to_string(static_cast<int>(shelfLife)) + "일";
            if (edible)
            {
                detail += " · 신선도 1~25%: " + NutritionLabel(ItemNutrition(item, .25f)) +
                          " · 신선도 0%: " + NutritionLabel(ItemNutrition(item, 0.f));
            }
        }
        snapshot.gameplay.push_back({"food-reference", HarvestableObject::Name(item), detail});
    }
    constexpr struct
    {
        ResourceItem item;
        const char* effect;
    } clothingEffects[] = {
        {ResourceItem::WinterCoat, "의류 칸 · 기온이 8°C 미만일 때 추위로 인한 체온 하락을 막습니다."},
        {ResourceItem::RainCover, "의류 칸 · 비를 맞았을 때 생기는 체온 하락을 막습니다."},
        {ResourceItem::ShellVest, "의류 칸 · 물리 방어력이 3 올라갑니다."},
        {ResourceItem::OwlCloak, "의류 칸 · 밤에 추위나 비로 체온이 떨어지는 속도를 25% 줄입니다. 올빼미 호감도 2단계 보상입니다."}
    };
    for (const auto& entry : clothingEffects)
    {
        snapshot.gameplay.push_back({"clothing-reference", HarvestableObject::Name(entry.item), entry.effect});
    }

    const auto torchEffect = [](ResourceItem item)
    {
        return "꼬리 칸 · 주변을 비춥니다. 새 횃불은 장착 중 " +
               std::to_string(Inventory::MaxDurability(item)) + "초 동안 연소합니다.";
    };
    for (const auto item : {ResourceItem::Torch, ResourceItem::ResinTorch})
    {
        snapshot.gameplay.push_back({"tool-reference", HarvestableObject::Name(item), torchEffect(item)});
    }

    const auto equipmentEffect = [](ResourceItem item, const char* effect)
    {
        return std::string(effect) + " · 최대 내구도 " + std::to_string(Inventory::MaxDurability(item));
    };
    const auto poultice = "선택해 사용 · " + NutritionLabel(ItemNutrition(ResourceItem::HerbalPoultice));
    const std::pair<ResourceItem, std::string> survivalEffects[] = {
        {ResourceItem::Umbrella, equipmentEffect(ResourceItem::Umbrella,
            "꼬리 칸 · 비와 낮 30°C 이상의 더위로 생기는 체온 변화를 막습니다")},
        {ResourceItem::IceBag, equipmentEffect(ResourceItem::IceBag,
            "의류 칸 · 낮과 밤 모두 기온이 30°C 이상일 때 더위로 인한 체온 상승을 막습니다")},
        {ResourceItem::NightLantern, "꼬리 칸 · 횃불보다 넓은 범위를 비추며 연료를 소모하지 않습니다. 올빼미 호감도 3단계 보상입니다."},
        {ResourceItem::FiberBag, "가방 칸 · Tab 인벤토리의 일반 칸이 7→13칸으로 늘고, 일반 재료 묶음 한도가 64→128개로 늘어납니다."},
        {ResourceItem::HerbalPoultice, poultice},
        {ResourceItem::ClimateHerb, "선택해 사용 · 60초 동안 더위와 추위로 인한 체온 변화를 완화합니다."},
        {ResourceItem::Bucket, "도구 칸 · 얼지 않은 호숫가에서 R을 눌러 물을 담습니다."},
        {ResourceItem::WaterBucket, "밤꽃차 같은 조리법에 쓰입니다. 제작에 물을 쓰면 빈 양동이로 돌아옵니다."},
        {ResourceItem::CampfireKit, "설치형 · 주변을 밝히고 체온을 보호합니다. 목재 1개로 연료 60초를 보충하며 최대 240초까지 채웁니다. 과일을 굽거나 냄비를 올릴 수 있습니다."},
        {ResourceItem::ClayPot, "선택 후 모닥불에서 R · 불이 켜진 모닥불에 올리면 수프와 차를 조리할 수 있습니다. 빈손으로 R을 눌러 회수합니다."},
        {ResourceItem::CookingKit, "설치형 · 가까이에서 R로 음식 제작창을 열고 조리대가 필요한 요리를 만들 수 있습니다."},
        {ResourceItem::StorageKit, "설치형 · R로 12칸 보관함을 엽니다. 음식의 남은 보존 시간은 가방에 둘 때의 두 배입니다."},
        {ResourceItem::DryingRackKit, "설치형 · R로 바나나·버섯·미역을 건조합니다. 신선도 25% 초과가 필요하며 게임 내 반나절 뒤 회수할 수 있습니다."},
        {ResourceItem::GardenKit, "설치형 · 최대 2개. 바나나나 코코넛을 선택해 R로 심습니다. 바나나는 2일, 코코넛은 3일 뒤 수확하며 여름 바나나와 가을 코코넛은 수확량이 1개 늘어납니다."},
        {ResourceItem::Rope, "제작 재료 · 식물 섬유로 만들며 가방, 건조대, 양동이 등에 사용합니다."},
        {ResourceItem::FieldNotebook, "선택하거나 소지 중 J로 탐사 기록을 열고 닫습니다."}
    };
    for (const auto& entry : survivalEffects)
    {
        snapshot.gameplay.push_back({"survival-reference", HarvestableObject::Name(entry.first), entry.second});
    }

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
    constexpr const char* equipmentNames[] = {"도구", "꼬리 광원", "가방", "의류"};
    const auto addSlot = [&](int index, std::string label)
    {
        const auto& slot = inventory.At(index);
        if (index == inventory.SelectedIndex())
        {
            label += " · 선택";
        }
        std::string detail = ItemStackLabel(slot);
        if (slot.count > 0 && slot.durability > 0)
        {
            detail += " · 내구도 " + std::to_string(slot.durability);
        }
        if (slot.count > 0 && slot.freshSpan > 0)
        {
            detail += " · 신선도 " + std::to_string(std::lround(inventory.Freshness(index) * 100.f)) + "%";
        }
        snapshot.gameplay.push_back({"inventory-live", std::move(label), std::move(detail)});
    };
    for (int i = 0; i < inventory.OrdinaryCapacity(); ++i)
    {
        addSlot(i, "가방 " + std::to_string(i + 1));
    }
    for (int i = 0; i < Inventory::EquipmentSlots; ++i)
    {
        addSlot(Inventory::EquipmentIndex(i), equipmentNames[i]);
    }
    for (const auto& event : level->MonitorEvents())
    {
        snapshot.gameplay.push_back({event.category, event.label, event.detail});
    }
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
        CollectFacilities(*level, world.elapsed, snapshot);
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
    const bool frozen = time.LakeFrozen();
    const auto percent = [](float value)
    {
        return std::to_string(std::lround(value * 100.f)) + "%";
    };
    const auto daysPerSeason = TimeWeatherManager::Instance().Settings().daysPerSeason;
    snapshot.gameplay.push_back({"environment", "강수",
                                 time.HasPrecipitation() ? (time.raining ? "비" : "눈") : "없음"});
    snapshot.gameplay.push_back({"environment", "지면 습윤도", percent(time.groundWetness)});
    snapshot.gameplay.push_back({"environment", "적설도", percent(time.snowCover)});
    snapshot.gameplay.push_back({"environment", "호수 결빙", frozen ? "얼어 있음" : "얼지 않음"});
    snapshot.gameplay.push_back({"environment", "호수 수위 감소 효과",
                                 frozen ? "결빙 중" : percent(time.LakeDrawdown(daysPerSeason))});
    const bool canFillBucket = inventory.At(Inventory::EquipmentIndex(0)).count == 1 &&
                               level->CanFillBucket(world.player);
    const char* bucketStatus = atBase ? "탐사지역 호숫가에서 가능"
                               : frozen ? "결빙으로 불가"
                               : canFillBucket ? "가능" : "빈 양동이 장착·호숫가 접근 필요";
    snapshot.gameplay.push_back({"environment", "현재 위치에서 물 담기",
                                 bucketStatus});
    for (const auto& change : level->SurvivalHealthHistory())
    {
        snapshot.gameplay.push_back({"survival-health", std::to_string(change.timestampMs),
                                     std::string(change.reason) + "|" + std::to_string(change.delta)});
    }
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
    struct ResourceCount
    {
        int sites = 0;
        int available = 0;
        int fruitWaiting = 0;
        int fruitAvailable = 0;
        double earliest = 0;
    };
    std::array<ResourceCount, static_cast<size_t>(ResourceItem::Count)> resourceCounts{};
    const auto countResource = [&](const HarvestableObject& resource)
    {
        const bool base = level->InBaseCamp(resource.position);
        const bool available = resource.AvailableToHarvest();
        if (resource.Item() == ResourceItem::Snail && atBase == base)
        {
            ++snailSites;
            availableSnails += available;
        }
        if (base || resource.Item() == ResourceItem::Count)
        {
            return;
        }
        auto& count = resourceCounts[static_cast<size_t>(resource.Item())];
        ++count.sites;
        count.available += available;
        if (resource.KeepsTree())
        {
            for (unsigned i = 0; i < resource.FruitCount(); ++i)
            {
                const bool hasFruit = resource.FruitAvailable(i);
                count.fruitAvailable += hasFruit;
                count.fruitWaiting += !hasFruit;
            }
            const double readyAt = resource.FruitReadyAt();
            if (readyAt > 0 && (count.earliest == 0 || readyAt < count.earliest))
            {
                count.earliest = readyAt;
            }
        }
    };
    for (const auto& resource : level->resources)
    {
        countResource(resource);
    }
    for (const auto& chunk : level->infiniteWorld.Chunks())
    {
        for (const auto& resource : chunk.second.resources)
        {
            countResource(resource.harvest);
        }
    }
    for (const auto& entry : gatherables)
    {
        const auto& count = resourceCounts[static_cast<size_t>(entry.item)];
        std::string detail = std::to_string(count.available) + "/" + std::to_string(count.sites) + "지점 채집 가능";
        if (entry.item == ResourceItem::Banana || entry.item == ResourceItem::Coconut)
        {
            detail += " · 열매 " + std::to_string(count.fruitAvailable) + "개 · 재생 대기 " +
                      std::to_string(count.fruitWaiting) + "개";
            if (count.fruitWaiting && time.season == Season::Winter)
            {
                detail += " · 겨울 재생 중지";
            }
            else if (count.earliest > 0)
            {
                const double day = TimeWeatherManager::Instance().Settings().secondsPerDay;
                const auto hours = std::lround(std::ceil(std::max(0., count.earliest - world.elapsed) * 24. / day));
                detail += " · 가장 빠른 재생까지 게임 내 " + std::to_string(hours) + "시간";
            }
        }
        else if (entry.item == ResourceItem::Snail || entry.item == ResourceItem::Seaweed)
        {
            if (frozen)
            {
                detail += " · 겨울 결빙";
            }
            else if (entry.item == ResourceItem::Snail && !time.isNight)
            {
                detail += " · 밤에 채집 가능";
            }
        }
        else if (entry.item == ResourceItem::NightFlower && !time.isNight)
        {
            detail += " · 밤에 채집 가능";
        }
        if (entry.item == ResourceItem::Twig || entry.item == ResourceItem::Resin)
        {
            detail = "목재 나무의 확률 드롭";
        }
        snapshot.gameplay.push_back({"gathering-live", HarvestableObject::Name(entry.item), detail});
    }
    snapshot.gameplay.push_back({"resources", "로드된 다슬기 채집 가능 지점",
                                 std::to_string(availableSnails) + " / " + std::to_string(snailSites)});
    snapshot.gameplay.push_back({"resources", "수지 드롭 확률 · 기본 / 현재 적용",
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
    int outdoors = 0;
    int indoors = 0;
    int running = 0;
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
        const bool indoor = !animal.visitingBase && animal.schedule == ResidentSchedule::Indoors;
        indoors += indoor;
        outdoors += active && !indoor;
        running += active && !indoor && animal.running;
        const bool pending = level->ResidentInvitationPending() && level->dialogueResident == static_cast<int>(i);
        const bool canInvite = level->HasBaseCamp() && animal.affection >= 99 && !animal.visitingBase;
        invited += animal.visitingBase;
        eligible += canInvite;
        const char* behavior = indoor ? "실내"
                               : !active ? "비활동"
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
        std::string nextReward = "모두 지급";
        if (animal.rewardStage >= 0 && animal.rewardStage < 3)
        {
            const auto target = AnimalNPC::RewardThresholds[animal.rewardStage];
            nextReward = animal.affection >= target ? "조건 충족 · 대화로 수령"
                         : "다음 보상까지 호감도 " + std::to_string(target - animal.affection) +
                               "점 (기준 " + std::to_string(target) + ")";
        }
        snapshot.gameplay.push_back({"resident-next-reward", revision + id, std::move(nextReward)});
        if (animal.appearance.number != 0)
        {
            snapshot.gameplay.push_back({"resident-appearance", revision + id,
                                         std::to_string(animal.appearance.number) + "번 · " +
                                             percent(animal.appearance.size)});
        }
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
    snapshot.gameplay.push_back({"resident-activity", "야외 활동", std::to_string(outdoors) + "명"});
    snapshot.gameplay.push_back({"resident-activity", "실내", std::to_string(indoors) + "명"});
    snapshot.gameplay.push_back({"resident-activity", "야외 중 비·눈을 피해 뛰는 주민",
                                 std::to_string(running) + "명"});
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
            snapshot.gameplay.push_back({"combat-live", "의뢰 몬스터 · " + id,
                                         "체력 " + std::to_string(enemy.health) + "/" +
                                             std::to_string(enemy.maxHealth) +
                                             (enemy.hitFlash > 0 ? " · 피격" : " · 활동")});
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
            const char* state = monster ? MonsterCombatState(human, world.paused)
                                : world.paused ? "일시정지" : HumanStateName(human.state);
            snapshot.entities.push_back({human.id, name, state,
                                         "exploration", monster, position(human.position)});
            if (monster)
            {
                snapshot.gameplay.push_back({"combat-live", std::string(name) + " · " + human.id,
                                             "체력 " + std::to_string(human.health) + "/" +
                                                 std::to_string(MonsterHealth(human.species)) + " · " + state});
            }
        }
    }
    if (level->grizzly.Active() && world.scene.Find(GrizzlyBoss::Id(level->seed)))
    {
        snapshot.gameplay.push_back({"combat-live", "거대 그리즐리",
                                     "체력 " + std::to_string(level->grizzly.health) + "/" +
                                         std::to_string(GrizzlyBoss::MaximumHealth) + " · " +
                                         level->grizzly.PatternName()});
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
