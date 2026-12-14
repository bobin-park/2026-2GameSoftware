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
const char* HouseStyleName(WorldDevelopment::VillageHouseStyle style)
{
    using Style = WorldDevelopment::VillageHouseStyle;
    switch (style)
    {
    case Style::Thatch:
        return "0단계 짚 움집";
    case Style::Timber:
        return "1단계 나무 오두막";
    case Style::Tiled:
        return "2단계 기와지붕 집";
    case Style::Brick:
        return "3단계 벽돌집";
    }
    return "";
}

std::string NextVillageProject(WorldDevelopment::VillageFunds funds)
{
    if (funds.NextProjectCost() == 0)
    {
        ++funds.fundedProjects;
    }

    constexpr const char* projects[] = {"광장 모닥불", "건조대", "나무 타일 포장", "나무 선반·점토 냄비",
                                         "흔들의자", "마을 외곽 등불", "마을 확장·새 주택", "",
                                         "외곽 울타리·개방 통로", "당근 텃밭·물통"};
    const auto project = funds.fundedProjects + 1;
    const char* name = funds.fundedProjects < static_cast<std::int64_t>(std::size(projects))
        ? projects[funds.fundedProjects] :
        project == WorldDevelopment::VillageStonePavingStage ? "석재 타일 포장" :
        project == WorldDevelopment::VillageStoneFenceStage ? "돌 울타리 교체" :
        project == WorldDevelopment::VillageShellPavingStage ? "조개 장식 타일 포장" : "마을 정비";
    const auto level = project * WorldDevelopment::VillageFunds::LevelsPerProject;
    const int cost = funds.NextProjectCost();
    const int shortage = std::max(0, cost - funds.savedGold);
    return "Lv." + std::to_string(level) + " · " + name + " · " + std::to_string(cost) + "골드" +
           (shortage > 0 ? " (금고 " + std::to_string(shortage) + " 부족)" : "");
}

const char* FacilityActivity(const ResidentFacilityRest& rest)
{
    if (rest.prop < 0)
    {
        return nullptr;
    }
    if (rest.remaining <= 0.f)
    {
        return "마을 시설로 이동 중";
    }
    switch (rest.activity)
    {
    case ResidentFacilityActivity::Seat: return "흔들의자에 앉아 쉬는 중";
    case ResidentFacilityActivity::Warm: return "모닥불 곁에서 쉬는 중";
    case ResidentFacilityActivity::Garden: return "텃밭을 살피는 중";
    }
    return nullptr;
}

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
    if (npc.attackProjectile.remainingRange > 0.f)
    {
        return npc.species == MonsterSpecies::Bee ? "벌침 비행 중" : "독액 비행 중";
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
        if (npc.attackCooldown > impact)
        {
            return npc.stabsSinceShot < HumanNPC::StabsBeforeShot ? "찌르기 준비" :
                   npc.species == MonsterSpecies::Bee ? "벌침 발사 준비" : "독액 발사 준비";
        }
        if (npc.attackCooldown > recovery)
        {
            return "공격 후 회복";
        }
    }
    switch (npc.state)
    {
    case HumanState::Chase: return "추적";
    case HumanState::Return: return "복귀";
    case HumanState::Flee: return "도주";
    default: return "배회";
    }
}

const char* HarvestToolActivity(ResourceItem item, bool axe, bool pickaxe)
{
    if (item == ResourceItem::Wood && axe)
    {
        return "도끼로 벌목 중";
    }
    if (item == ResourceItem::Stone && pickaxe)
    {
        return "곡괭이로 채석 중";
    }
    return nullptr;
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
        "거점에서 목재와 돌을 채집하고 생존 탭에서 모닥불을 제작합니다. 모닥불을 설치해 과일을 구워 먹습니다.",
        "미니맵 목표를 따라 자원을 채집하고 집 버튼 또는 바닥 문으로 돌아옵니다. 첫 탐사 중 기본 횃불의 연료가 유지됩니다.",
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
    using Profession = WorldDevelopment::ResidentProfession;
    for (const auto profession : {Profession::Mayor, Profession::Carpenter, Profession::Mason, Profession::Cook,
                                  Profession::PatrolGuard, Profession::WanderingHunter, Profession::Blacksmith,
                                  Profession::Herbalist})
    {
        const auto stats = WorldDevelopment::ProfessionStats(profession);
        std::string detail = "체력 " + std::to_string(stats.health) + "% · 공격 속도 " +
                             std::to_string(stats.attackSpeed) + "% · 이동 속도 " +
                             std::to_string(stats.moveSpeed) + "%";
        const auto bonus = [&](const char* label, int percent)
        {
            detail += " · " + std::string(label) + " +" + std::to_string(percent - 100) + "%";
        };
        if (stats.defense > 100)
        {
            bonus("방어", stats.defense);
        }
        if (stats.monsterDamage > 100)
        {
            bonus("몬스터 공격력", stats.monsterDamage);
        }
        if (stats.gathering > 100)
        {
            bonus(profession == Profession::Carpenter ? "벌목 속도" :
                  profession == Profession::Mason ? "채석 속도" : "약초 채집 속도", stats.gathering);
        }
        if (stats.production > 100)
        {
            bonus(profession == Profession::Cook ? "조리 속도" : "장비 제작 속도", stats.production);
        }
        if (profession == Profession::Mayor)
        {
            detail += " · 몬스터 피해 면역";
        }
        snapshot.gameplay.push_back({"resident-profession-stats", WorldDevelopment::ProfessionName(profession), detail});
    }
    snapshot.gameInfo = {
        {"거점과 탐사지역", "바닥 문으로 왕복하거나 거점에서 H로 탐사지역에 이동합니다.", "구현", "FirstLevel"},
        {"시작 튜토리얼", "도구 제작 → 첫 끼니 → 밤 탐사 → 주민 대화", "구현", "BaseTutorial"},
        {"야간 채집", "다슬기는 호수가 얼지 않은 계절의 밤에 채집할 수 있으며 다음 밤에 다시 나옵니다. 겨울에는 호수가 얼어 미역·다슬기 채집과 양동이 물 담기가 막힙니다.", "구현", "HarvestableObject"},
        {"목재와 수지", "목재 2~3개, 수지 기본 낮 35%·밤 65% 및 계절 보정", "구현", "TreeHarvestRewards"},
        {"주민 초대", "종별 호감도 99부터 대화한 주민 한 명을 초대할 수 있습니다. 수락 시 해당 종 호감도는 0이 됩니다.", "구현", "AnimalNPC"},
        {"주민 호감도", "주민 한 명당 하루 첫 대화 +5가 같은 종의 공유 호감도에 누적됩니다.", "구현", "FirstLevel"},
        {"주민 장비 성장", "손채집 가능 · 벌목 3레벨 이상 및 도끼 보유 · 채석 5레벨 이상 및 곡괭이 보유 · 7레벨 전투봉(반격 피해 +6) · 등껍질 조끼는 대장장이 제작 후 진열대에서 수령(기본 피해 감소 3, 최소 피해 1)", "구현", "WorldDevelopment"},
        {"마을 전투와 긴급 증원", "마을 안에서 주민 한 명을 동시에 공격하는 몬스터는 한 마리입니다. 마을 주민은 HP 35% 이하에서 이장 집 앞으로 후퇴합니다. 처음 5초 동안 추가 공격을 피하고 HP 70% 이상에서 일과를 재개합니다. 이장 포함 생존자가 두 명 이하로 하루 동안 유지되면 Lv.1 이주 주민을 한 명 충원합니다.", "구현", "VillageEconomy"},
        {"주민 체력 회복", "체력 60% 이하인 주민은 음식이나 의자 휴식을 우선합니다. 의자에서 5초 휴식하면 최대 체력의 25%를 회복하고, 체력 25% 이하에서는 땀이 보입니다.", "구현", "ResidentFacilityRest"},
        {"주민 직업", "기본 직업은 한 명씩 배정하고, 추가 주민은 석공·목수·약초꾼·순찰대원 순서로 배정합니다. 일반 주민은 7레벨에 직업을 얻습니다. 전투로 결원이 생기면 이장이 같은 종 떠돌이 사냥꾼을 마을 금화로 자동 영입합니다. 영입된 주민은 레벨에 맞는 직업 중 마을에 없는 직업을 먼저 맡습니다. 이장과 대화해 직접 영입할 수도 있습니다.", "구현", "WorldDevelopment"},
        {"약초꾼 텃밭 일과", "50레벨 텃밭 공사가 끝나면 물통을 들고 가까운 연못으로 이동합니다. 물을 길어 5초간 텃밭을 돌본 뒤 당근 3개를 공동 상자에 보관합니다. 연못이 얼거나 접근할 수 없으면 기존 일과를 합니다.", "구현", "VillageEconomy"},
        {"약초꾼", "마을에서 별도로 배정된 주민이 7레벨에 약초꾼이 됩니다. 식물 섬유, 버섯, 밤꽃과 기후 약초를 우선 채집합니다.", "구현", "WorldDevelopment"},
        {"이장", "마을 이장은 1레벨부터 초록색 금장 모자를 씁니다. 활동 시간이 끝나거나 비·눈이 오면 일반 주민 최대 두 명과 함께 집 앞을 순찰합니다. 몬스터에게 피해를 받지 않으며 전투봉으로 강하게 반격합니다.", "구현", "WorldDevelopment"},
        {"주민 거래", "아이템을 주민에게 드래그한 뒤 1 판매·2 선물. 곰–꿀방울, 토끼–당근, 미어켓–점토, 부엉이–목재는 판매가 2배입니다.", "구현", "FirstLevel"},
        {"벌·전갈 원거리 공격", "벌과 전갈은 근접 찌르기 5회 후 원거리 발사 1회를 반복합니다. 벌은 벌침 한 발을 직선으로 쏘고 전갈은 독액을 발사합니다. 이동 중인 대상도 투사체 경로에 닿으면 피해를 받고, 장애물은 발사를 막습니다.", "구현", "InfiniteWorldManager"},
        {"주민 도구 모션", "주민의 벌목과 채석에는 플레이어 도구 사용 모션의 오른팔과 손잡이 움직임을 체형에 맞춰 적용합니다.", "구현", "SpriteWorldRenderer"},
        {"몬스터 전투 성장", "일반 몬스터는 레벨당 추적 거리와 이동 속도가 1.5%, 공격 진행 속도가 2% 증가합니다. 벌과 전갈은 기본 공격 진행 속도의 70%를 적용한 뒤 레벨 보너스를 받습니다. 21레벨에서 전투 속도 보너스가 상한에 도달하며 피격 경직은 짧아집니다.", "구현", "HumanNPC"},
        {"월드 성장", "주민과 일반 몬스터의 경험치에 경과한 월드 하루당 8 XP의 기준치를 적용합니다.", "구현", "InfiniteWorldManager"},
        {"마을 레벨과 공사", "금고 수입 1골드당 마을 경험치 1을 얻고 12 경험치마다 레벨이 오릅니다. 5레벨 단위로 공사가 열리고 금고에서 비용을 지불합니다. 개발 빌드 F10은 중앙 마을과 로드된 외곽 마을을 5레벨 올리고 해당 공사를 즉시 완료합니다.", "구현", "WorldDevelopment"},
        {"주민과 몬스터의 전투", "일반 몬스터가 선공하고 주민은 피격 시 반격합니다. 주민의 반격 간격은 1레벨 2.30초에서 21레벨 1.15초까지 줄어듭니다.", "구현", "InfiniteWorldManager"},
        {"보스 등장 효과음", "보스 최초 등장, F5 테스트 소환 때 재생됩니다.", "구현", "boss-appearance.wav"},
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
    for (const auto item : {ResourceItem::Torch, ResourceItem::ResinTorch, ResourceItem::WaxTorch})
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
        if (IsCraftedWeapon(recipe.output))
        {
            snapshot.gameplay.push_back({"tool-reference", HarvestableObject::Name(recipe.output), recipe.description});
        }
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
                snapshot.gameInfo.push_back({HarvestableObject::Name(offer.kit), std::to_string(offer.price) + "코인",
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
        if (resource.ReplacesScenery() && cell >= 0)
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
            if (!chunk.second.village.houses.empty())
            {
                addMarker(16, chunk.second.village.center);
            }
            for (const auto& resource : chunk.second.resources)
            {
                if (!resource.loose)
                {
                    addResource(resource.harvest);
                }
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
    player.experience = stats.experience;
    player.requiredExperience = stats.RequiredExperience();
    player.attack = stats.Attack();
    player.defense = level->Defense();
    const auto tool = inventory.Tool();
    snapshot.gameplay.push_back({"player-combat", "장착 도구",
                                 tool == ResourceItem::Count ? "맨손" : HarvestableObject::Name(tool)});
    snapshot.gameplay.push_back({"player-combat", "부메랑",
                                 !level->boomerang.active ? "투척 대기" :
                                 level->boomerang.returning ? "돌아오는 중" : "날아가는 중"});
    snapshot.gameplay.push_back({"player-combat", "코코넛 폭탄",
                                 level->coconutBomb.active ? "투척 중" : level->bombFlash > 0.f ? "폭발" : "투척 대기"});
    snapshot.gameplay.push_back({"player-combat", "중독",
                                 level->playerVenom.remaining > 0.f
                                     ? std::to_string(static_cast<int>(std::ceil(level->playerVenom.remaining))) + "초 남음"
                                     : "정상"});

    const auto arrivals = level->infiniteWorld.BossArrivals();
    constexpr const char* bossNames[] = {"여왕 말벌", "대왕 전갈"};
    for (size_t i = 0; i < arrivals.size(); ++i)
    {
        const auto& arrival = arrivals[i];
        const std::string kills = std::to_string(arrival.kills) + " / " +
                                  std::to_string(InfiniteWorldManager::BossArrivalKills);
        const std::string state = arrival.inProgress ? "조우 진행 중" :
            (arrival.kills >= InfiniteWorldManager::BossArrivalKills || arrival.hoursUntilEligible <= 0.)
                ? "등장 조건 충족 · 탐사지역 외곽에서 자리 탐색"
                : "시간 조건까지 게임 내 약 " +
                    std::to_string(static_cast<std::int64_t>(std::ceil(arrival.hoursUntilEligible))) + "시간";
        snapshot.gameplay.push_back({"boss-arrival", bossNames[i], kills + "|" + state});
    }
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
        snapshot.gameplay.push_back({"base", "보유 코인", std::to_string(stats.gold) + "코인"});
        const auto facilities = std::count_if(level->home.facilities.begin(), level->home.facilities.end(),
                                               [&](const HomeFacility& facility)
        {
            return level->InBaseCamp(facility.position);
        });
        snapshot.gameplay.push_back({"base", "설치된 시설·장식", std::to_string(facilities) + "개"});
        CollectFacilities(*level, world.elapsed, snapshot);
        const int price = level->BaseExpansionPrice();
        snapshot.gameplay.push_back({"base", "다음 확장", price > 0 ? std::to_string(price) + "코인" : "최대 확장"});
        snapshot.regionMap = {true, position(level->TravelHatch(world.player)),
                              position(atBase ? FirstLevel::BaseCampCenter() : Vec3{}),
                              atBase ? level->CurrentBaseCampHalfSize() : 0.f};
        snapshot.villages.push_back({"base-camp", "거점 마을", atBase ? "현재 구역" : "이동 가능"});
    }
    snapshot.villages.push_back({"exploration", "탐사지역", atBase ? "이동 가능" : "현재 구역"});
    const auto suppliesText = [](const VillageEconomy::Supplies& supplies)
    {
        std::string result;
        for (size_t i = 0; i < supplies.size(); ++i)
        {
            if (supplies[i] > 0)
            {
                result += (result.empty() ? "" : " · ") +
                          std::string(HarvestableObject::Name(static_cast<ResourceItem>(i))) +
                          " ×" + std::to_string(supplies[i]);
            }
        }
        return result.empty() ? std::string("비어 있음") : result;
    };
    const auto addVillageSupplies = [&](const std::string& id, const VillageEconomy& economy)
    {
        const std::string drying = economy.drying == ResourceItem::Count ? "비어 있음" :
                                   std::string(HarvestableObject::Name(economy.drying)) +
                                   (world.elapsed >= economy.dryingReadyAt ? " (회수 가능)" : " (건조 중)");
        snapshot.gameplay.push_back({"settlement-stock", id, suppliesText(economy.stock)});
        snapshot.gameplay.push_back({"settlement-drying", id, drying});
        snapshot.gameplay.push_back({"settlement-display", id, suppliesText(economy.display)});
    };
    for (const auto& village : level->settlements)
    {
        const auto mayor = village.mayor >= 0 ? level->residents[village.mayor].name : "공석";
        using Kind = FirstLevel::Settlement::PropKind;
        const auto extraHouses = std::count_if(village.props.begin(), village.props.end(), [&](const auto& prop)
        {
            return prop.kind == Kind::House && prop.IsPresent(village.funds.fundedProjects);
        });
        const std::string development = "주택 " + std::to_string(village.houseCount + extraHouses) + "채 · 금고 " +
                                        std::to_string(village.funds.savedGold) + "G · Lv." +
                                        std::to_string(village.funds.Level()) + " · 공사 " +
                                        std::to_string(village.funds.fundedProjects) + "단계 · 이장 " + mayor;
        const auto id = village.Id(level->seed);
        snapshot.villages.push_back({id, village.Name(), development});

        constexpr const char* names[] = {"울타리", "열린 문", "모닥불", "흔들의자",
                                         "등불", "건조대", "나무 선반", "당근 텃밭", "물통", "확장 주택"};
        std::array<int, std::size(names)> counts{};
        for (const auto& prop : village.props)
        {
            if (prop.IsPresent(village.funds.fundedProjects))
            {
                ++counts[static_cast<size_t>(prop.kind)];
            }
        }
        std::string installed = village.funds.fundedProjects >= WorldDevelopment::VillagePavingStage
                                    ? HarvestableObject::Name(WorldDevelopment::VillagePavingMaterial(village.funds.fundedProjects))
                                    : "";
        if (village.funds.fundedProjects >= WorldDevelopment::VillageClayPotStage)
        {
            installed += " · 점토 냄비";
        }
        for (size_t i = 0; i < counts.size(); ++i)
        {
            if (counts[i] > 0)
            {
                const char* name = i == static_cast<size_t>(FirstLevel::Settlement::PropKind::Fence)
                    ? HarvestableObject::Name(WorldDevelopment::VillageFenceMaterial(village.funds.fundedProjects))
                    : names[i];
                installed += (installed.empty() ? "" : " · ") + std::string(name);
                if (counts[i] > 1)
                {
                    installed += " ×" + std::to_string(counts[i]);
                }
            }
        }
        snapshot.gameplay.push_back({"settlement-installed", id, installed.empty() ? "공사 시설 없음" : installed});
        snapshot.gameplay.push_back({"settlement-house-style", id,
                                     HouseStyleName(WorldDevelopment::HouseStyleForLevel(village.funds.Level()))});
        snapshot.gameplay.push_back({"settlement-next", id, NextVillageProject(village.funds)});
        addVillageSupplies(id, village);
    }
    for (size_t i = 0; i < level->houses.size(); ++i)
    {
        if (level->HouseSettlement(i) || !world.ActorActive("house/" + std::to_string(i)))
        {
            continue;
        }
        const auto residentLevel = level->HouseResidentLevel(i);
        const auto style = WorldDevelopment::StandaloneHouseStyleForLevel(residentLevel);
        const auto title = "단독 주택 " + std::to_string(i + 1);
        const auto resident = residentLevel > 0 ? "거주 주민 Lv." + std::to_string(residentLevel) : "빈집";
        snapshot.gameplay.push_back({"standalone-house", title, resident + " · " + HouseStyleName(style)});
    }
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
        const bool stormRunning = animal.running && time.HasPrecipitation() &&
                                  animal.encounter == ResidentEncounter::None;
        running += active && !indoor && stormRunning;
        const auto profession = level->ResidentProfessionAt(i);
        const bool pending = level->ResidentInvitationPending() && level->dialogueResident == static_cast<int>(i);
        const bool canInvite = level->HasBaseCamp() && animal.affection >= 99 && !animal.visitingBase &&
                               animal.successorAt < 0. && animal.vitality > 0 &&
                               profession != WorldDevelopment::ResidentProfession::Mayor;
        invited += animal.visitingBase;
        eligible += canInvite;
        const char* facilityActivity = FacilityActivity(animal.facilityRest);
        const char* gardenActivity = animal.gardenDuty.Activity();
        const bool producing = animal.production.Weight(world.elapsed) > 0.f;
        const bool mayorOnDuty = profession == WorldDevelopment::ResidentProfession::Mayor &&
            (!level->ResidentOnSchedule(animal, time) || time.HasPrecipitation());
        const auto target = static_cast<size_t>(animal.forage.target);
        const char* toolActivity = animal.forage.progress > 0.f && !animal.walking &&
            target < level->resources.size() ? HarvestToolActivity(level->resources[target].Item(),
                                                                  animal.hasVillageAxe, animal.hasVillagePickaxe)
                                             : nullptr;
        const char* behavior = indoor ? "실내"
                               : !active ? "비활동"
                               : world.paused ? "일시정지"
                               : level->dialogueResident == static_cast<int>(i) ? "대화 중"
                               : animal.detouring ? "장애물 우회 중"
                               : animal.moveStall > 0.f ? "길이 막힘 · 경로 확인 중"
                               : animal.villageDefense.retreating ? "이장 집 앞으로 후퇴·회복 중"
                               : mayorOnDuty ? (animal.walking ? "마을 집 앞 순찰 중" : "마을 지킴이 근무 중")
                               : stormRunning ? "비·눈을 피해 뛰는 중"
                               : animal.schedule == ResidentSchedule::Returning && !animal.visitingBase ? "귀가 중"
                               : animal.atShelter && animal.shelter == ResidentShelter::Shade ? "나무 그늘에서 쉬는 중"
                               : !animal.shelterRoute.empty() ? "날씨를 피해 이동 중"
                               : gardenActivity ? gardenActivity
                               : producing ? "공동 작업 제작 중"
                               : animal.expedition.phase == ResidentExpedition::Phase::Scout ? "마을 밖 탐사 중"
                               : animal.expedition.phase == ResidentExpedition::Phase::Return ? "탐사 후 귀환 중"
                               : animal.cargo == ResidentCargo::Prepared && animal.carriedSupply != ResourceItem::Count
                                   ? "완성품을 진열대로 운반 중"
                               : facilityActivity ? facilityActivity
                               : animal.furniturePause > 0.f ? "거점 가구 둘러보는 중"
                               : animal.furnitureVisit ? "거점 가구로 이동 중"
                               : toolActivity ? toolActivity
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
        if (level->ResidentSettlement(i))
        {
            std::string equipment;
            const auto addEquipment = [&](bool equipped, const char* text)
            {
                if (equipped)
                {
                    equipment += (equipment.empty() ? "" : " · ") + std::string(text);
                }
            };
            addEquipment(animal.hasVillageAxe, "도끼 (나무 채집 ×1.5)");
            addEquipment(animal.hasVillagePickaxe, "곡괭이 (돌 채집 ×1.5)");
            addEquipment(animal.hasVillageWeapon, "전투봉 (타격 +6)");
            addEquipment(animal.hasVillageArmor, "방어 조끼 (피해 −3)");
            snapshot.gameplay.push_back({"resident-village-equipment", revision + id,
                                         equipment.empty() ? "수령 장비 없음" : equipment});
        }
        const bool recoveringRoute = active && !world.paused && animal.MovementRecoveryPending();
        snapshot.gameplay.push_back({"resident-daily", revision + id,
            "Lv." + std::to_string(animal.growth.Level()) + " · XP " + std::to_string(animal.growth.experience) +
                " · " + WorldDevelopment::ProfessionName(profession) + " · " +
                (animal.successorAt >= 0. ? (level->ResidentSettlement(i) ? "전투 결원" : "후임 대기")
                    : recoveringRoute || mayorOnDuty || toolActivity ? behavior : level->ResidentDailyActivity(i)) +
                (recoveringRoute && animal.forage.target >= 0 ? " · 채집 목표 유지" : "")});
        if (animal.encounter != ResidentEncounter::None)
        {
            snapshot.gameplay.push_back({"resident-encounter", revision + id,
                                         std::string(animal.EncounterActivity()) + " · HP " +
                                             std::to_string(animal.vitality) + "/" +
                                             std::to_string(level->ResidentMaxVitality(i))});
        }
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
            const auto* village = level->ResidentSettlement(i);
            snapshot.entities.push_back({revision + id, name, behavior,
                                         animal.visitingBase ? "base-camp" :
                                         village ? village->Id(level->seed) : "exploration",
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
        const auto& chunk = entry.second;
        const bool hasVillage = !chunk.village.houses.empty();
        const std::string villageId = hasVillage ? chunk.id + "/village" : "exploration";
        if (hasVillage)
        {
            const char* biome = chunk.biome == Biome::Forest ? "숲" :
                                chunk.biome == Biome::Desert ? "사막" : "초원";
            const auto* economy = level->infiniteWorld.VillageEconomyAt(entry.first);
            const WorldDevelopment::VillageFunds funds = economy ? economy->funds : WorldDevelopment::VillageFunds{};
            using Kind = StreamVillage::Facility;
            constexpr const char* names[] = {"모닥불", "건조대", "나무 선반", "흔들의자", "등불",
                                             "울타리", "확장 주택", "텃밭", "물통"};
            std::array<int, std::size(names)> installed{};
            size_t houses = chunk.village.houses.size();
            for (const auto& prop : chunk.village.props)
            {
                if (prop.Active(funds.fundedProjects))
                {
                    ++installed[static_cast<size_t>(prop.kind)];
                    houses += prop.kind == Kind::House;
                }
            }
            std::string facilities = funds.fundedProjects >= WorldDevelopment::VillagePavingStage
                ? HarvestableObject::Name(WorldDevelopment::VillagePavingMaterial(funds.fundedProjects)) : "";
            if (installed[static_cast<size_t>(Kind::Fire)] &&
                funds.fundedProjects >= WorldDevelopment::VillageClayPotStage)
            {
                facilities += " · 점토 냄비";
            }
            for (size_t i = 0; i < installed.size(); ++i)
            {
                if (installed[i])
                {
                    const char* name = i == static_cast<size_t>(Kind::Fence)
                        ? HarvestableObject::Name(WorldDevelopment::VillageFenceMaterial(funds.fundedProjects))
                        : names[i];
                    facilities += (facilities.empty() ? "" : " · ") + std::string(name);
                    if (installed[i] > 1)
                    {
                        facilities += " ×" + std::to_string(installed[i]);
                    }
                }
            }
            snapshot.villages.push_back({villageId, std::string(biome) + " 외곽 마을",
                                         "Lv." + std::to_string(funds.Level()) + " · " +
                                         std::to_string(funds.savedGold) + "G · 공사 " +
                                         std::to_string(funds.fundedProjects) + "단계 · 주택 " +
                                         std::to_string(houses) + "채"});
            snapshot.gameplay.push_back({"settlement-installed", villageId,
                                         facilities.empty() ? "공사 시설 없음" : facilities});
            snapshot.gameplay.push_back({"settlement-house-style", villageId,
                                         HouseStyleName(WorldDevelopment::HouseStyleForLevel(funds.Level()))});
            snapshot.gameplay.push_back({"settlement-next", villageId, NextVillageProject(funds)});
            if (economy)
            {
                addVillageSupplies(villageId, *economy);
            }
            else
            {
                addVillageSupplies(villageId, VillageEconomy{});
            }
        }
        for (const auto& human : chunk.humans)
        {
            if (human.health <= 0 || !world.ActorActive(human.id))
            {
                continue;
            }
            const bool monster = human.role == HumanRole::Hunter;
            const char* name = monster ? human.DisplayName()
                               : entry.second.biome == Biome::Forest ? "곰 주민"
                               : entry.second.biome == Biome::Desert ? "미어캣 주민" : "토끼 주민";
            const char* facilityActivity = FacilityActivity(human.facilityRest);
            const char* gardenActivity = human.gardenDuty.Activity();
            const auto* economy = level->infiniteWorld.VillageEconomyAt(entry.first);
            const auto* worker = economy && human.villageSlot >= 0 ? &economy->workers[human.villageSlot] : nullptr;
            AnimalNPC localResident;
            localResident.species = StreamResidentSpecies(chunk.biome);
            const bool mayorOnDuty = human.villageSlot == static_cast<int>(StreamVillage::MayorSlot) &&
                (!localResident.Active(time) || time.HasPrecipitation());
            const char* toolActivity = nullptr;
            if (worker && human.forage.progress > 0.f && !human.moving)
            {
                const auto& chunks = level->infiniteWorld.Chunks();
                const auto site = chunks.find({human.forageChunkX, human.forageChunkZ});
                const auto target = static_cast<size_t>(human.forage.target);
                if (site != chunks.end() && target < site->second.resources.size() &&
                    !site->second.resources[target].loose)
                {
                    toolActivity = HarvestToolActivity(site->second.resources[target].harvest.Item(),
                                                       worker->axe, worker->pickaxe);
                }
            }
            const char* state = world.paused ? "일시정지"
                                : !monster && human.villageDefense.retreating ? "이장 집 앞으로 후퇴·회복 중"
                                : !monster && !human.retaliateAgainst.empty()
                                    ? (human.growth.Level() >= WorldDevelopment::ResidentProfessionLevel
                                           ? "몬스터 사냥 중" : "반격 중")
                                : human.moveStall > 0.f ? "길이 막힘 · 경로 확인 중"
                                : human.moving && Distance(human.waypoint, human.goal) > .15f ? "우회 경로 이동 중"
                                : mayorOnDuty ? (human.moving ? "마을 집 앞 순찰 중" : "마을 지킴이 근무 중")
                                : gardenActivity ? gardenActivity
                                : worker && worker->production.Weight(world.elapsed) > 0.f ? "공동 작업 제작 중"
                                : human.expedition.phase == ResidentExpedition::Phase::Scout ? "마을 밖 탐사 중"
                                : human.expedition.phase == ResidentExpedition::Phase::Return ? "탐사 후 귀환 중"
                                : worker && worker->item != ResourceItem::Count && worker->cargo == ResidentCargo::Prepared
                                    ? "완성품을 진열대로 운반 중"
                                : facilityActivity ? facilityActivity
                                : toolActivity ? toolActivity
                                : human.forage.progress > 0.f ? "채집 중"
                                : human.forage.target >= 0 ? "채집물로 이동 중"
                                : monster ? MonsterCombatState(human, false) : HumanStateName(human.state);
            const std::string actorName = human.villageSlot >= 0 ?
                std::string(name) + " · " + WorldDevelopment::ProfessionName(InfiniteWorldManager::VillageProfession(human)) :
                name;
            snapshot.entities.push_back({human.id, actorName, state,
                                         monster ? "exploration" : villageId, monster, position(human.position)});
            if (monster)
            {
                snapshot.gameplay.push_back({"combat-live", std::string(name) + " · " + human.id,
                                             "Lv." + std::to_string(human.growth.Level()) + " · XP " + std::to_string(human.growth.experience) + (human.seasonalBoss ? (human.Enraged() ? " · 격노" : " · 일반 단계") : "") + " · 체력 " +
                                                 std::to_string(human.health) + "/" +
                                                 std::to_string(human.MaxHealth()) + " · " + state});
            }
            else
            {
                std::string detail = "Lv." + std::to_string(human.growth.Level()) + " · XP " + std::to_string(human.growth.experience) + " · HP " +
                                     std::to_string(human.health) + "/" + std::to_string(human.MaxHealth()) +
                                     " · " + state;
                detail += " · ";
                detail += WorldDevelopment::ProfessionName(human.Profession());
                if (human.forage.target >= 0 && human.forage.progress == 0.f &&
                    (human.moveStall > 0.f || (human.moving && Distance(human.waypoint, human.goal) > .15f)))
                {
                    detail += " · 채집 목표 유지";
                }
                if (!human.retaliateAgainst.empty())
                {
                    detail += " · 대상 " + human.retaliateAgainst;
                }
                snapshot.gameplay.push_back({"stream-resident-live", std::string(name) + " · " + human.id, detail});
            }
        }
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
