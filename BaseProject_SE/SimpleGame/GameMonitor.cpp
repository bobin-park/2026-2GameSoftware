#include "stdafx.h"
#include "GameMonitor.h"
#include "FirstLevel.h"
#include "Profiler.h"
#include <Windows.h>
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

monitoring::Snapshot Collect(const World& world)
{
    CpuScope scope(CpuMetric::MonitorCollect);
    monitoring::Snapshot snapshot;
    const auto* level = world.firstLevel.get();
    const auto* learning = level;
    snapshot.player.position = {world.player.x, world.player.y, world.player.z};
    if (level)
    {
        const auto& stats = level->stats;
        auto& player = snapshot.player;
        player.statsAvailable = true;
        player.health = stats.health;
        player.maxHealth = stats.MaxHealth();
        player.level = stats.level;
        player.experience = stats.experience;
        player.requiredExperience = stats.RequiredExperience();
        player.attack = stats.Attack();
        player.defense = level->Defense();
        player.temperature = stats.Temperature();
    }
    snapshot.worldId = level ? "first-level/" + std::to_string(level->seed) : "tutorial";
    snapshot.channelId = "single-player-local";
    const std::string revision = "scene/" + std::to_string(world.sceneRevision) + "/";
    const auto& residents = level ? level->residents : world.residents;
    // Runtime progress is owned by StartingTutorial; Dr. Park has no world entity.
    const char* sceneTitles[] = {"새로운 이웃",
                                 "꼬리를 이용한 첫 채집",
                                 "내 손으로 만드는 도구",
                                 "도구로 넓어지는 채집",
                                 "한기에 대비하는 옷",
                                 "인사와 작은 선물",
                                 "경계 밖의 이웃",
                                 "이제 나의 첫 하루"};
    const char* sceneDescriptions[] = {
        "형체 없는 안내자 박박사가 먼저 말을 건다. E로 설명을 확인하고 첫 채집 단계로 넘어간다.",
        "과일/수중 자원을 클릭해 꼬리·도구 채집. 바나나 2개·미역 4개 누적 획득을 배운다.",
        "Tab 가방과 C 제작창을 열어 곡괭이·도끼 각 1개 제작. 초기 목재5·돌5 사용.",
        "숫자 슬롯으로 도구 선택 후 클릭 채집. 목재4·돌2를 얻으며 도구 제한과 내구도를 배운다.",
        "도입용 한기 사건에서 체온 바 확인. 목재2+미역4로 방한복 제작·착용하여 실제 냉기 보호를 확인한다.",
        "활동 중인 주민 E 대화 후 목재1개를 같은 주민에게 G 확인/확정으로 선물. 첫 대화 +5, 일반 선물 +5.",
        "마을 밖 지정 비선공 인간을 발견해 E→1 교감하고 귀환. 사냥꾼은 회피하며 필수 전투는 없다.",
        "박박사의 마무리 설명을 E로 확인하면 피프의 마을의 첫 불빛 의뢰가 자동으로 이어진다."};
    const char* durations[] = {"20초", "30초", "45초", "40초", "45초", "40초", "40초", "20초"};
    const bool survivalStart = learning && learning->intro.survivalMode;
    for (size_t i = 0; i < (survivalStart ? 1u : 8u); ++i)
    {
        snapshot.storyboard.push_back({std::to_string(i + 1),
                                       survivalStart ? "생존의 첫날" : sceneTitles[i],
                                       survivalStart ? learning->intro.Explanation() : sceneDescriptions[i],
                                       survivalStart ? "짧은 안내" : durations[i],
                                       !learning                                     ? "첫 레벨에서 진행"
                                       : learning->intro.stage > static_cast<int>(i) ? "완료"
                                       : learning->intro.stage == static_cast<int>(i)
                                           ? (learning->intro.speaking ? "박박사 설명 중" : "진행 중")
                                           : "대기",
                                       survivalStart ? "Docs/Survival_Start_Death_Recovery.md"
                                                     : "Docs/Starting_Tutorial_Storyboard.md"});
    }
    snapshot.gameInfo = {
        {"게임 개요",
         "동물 주민 공동체에서 생활·관계·탐험을 즐기는 싱글 플레이 2.5D RPG",
         "기획",
         "Docs/Initial_Game_Design.md"},
        {"플레이어",
         "원숭이 · 클릭 이동 · 꼬리·도구 채집/공격 · 도구 제작·착용",
         "구현",
         "Docs/Monkey_Player.md"},
        {"지역", "중앙 마을 / 강가 / 탐험지 · 외부 위험 청크 생성과 해제", "구현", "Docs/Infinite_World.md"},
        {"생활", "자원 채집 · 슬롯 인벤토리 · 도구/계절 생존용품 제작", "구현", "Docs/Crafting_Inventory.md"},
        {"생존",
         "계절 기후와 체온 · 위험 체온 HP 피해 · 장비/약초 보호",
         "구현",
         "Docs/Temperature_Survival.md"},
        {"주민 관계",
         "기존 4종 · 일반 선물 +5 / 계절 선물 +25 · 호감도 100 종족 특성",
         "구현",
         "Docs/Animal_Gifts.md"},
        {"향후 마을",
         "8종 구성 · 비활동 주택 잠금 · 신규 선물 아이템",
         "미구현 기획",
         "Docs/Initial_Game_Design.md"},
        {"인간",
         "위험 구역 사냥꾼 추적/귀환 · 비선공 주민 교감/기후 약초 보상",
         "구현",
         "Docs/Human_Ecosystem.md"},
        {"장기 콘텐츠",
         "농경·낚시·요리·공동체 성장·영속 저장은 후속 범위",
         "기획",
         "Docs/Initial_Game_Design.md"},
        {"기존 실행 튜토리얼",
         "꺼진 환영등을 위해 피프의 부탁 수락 → 숲의 수지·호숫가 햇돌 수집 → 브루노 수리 → 광장 점등과 주민 신뢰",
         "구현",
         "World::Interact / Docs/Initial_Game_Design.md"},
        {"개정 시작 튜토리얼",
         "가시울의 첫 하루: 채집 → 도구 제작/사용 → 방한복 제작/착용 → 대화/선물 → 외부 인간 → 귀환",
         "구현 · 박박사 자동 안내",
         "Docs/Starting_Tutorial_Storyboard.md"},
        {"첫 레벨 이야기",
         "이웃의 차에 쓸 약초 의뢰 반복 → 생활 의뢰 3회 후 선택 숲길 의뢰 → 침입자 처치와 보고 · 레벨 5 성장 목표",
         "구현",
         "FirstLevel::Interact / Docs/First_Level.md"}};
    if (level)
    {
        const int welcomeStage = level->welcomeComplete                       ? 4
                                 : level->welcomeRepaired                     ? 3
                                 : level->welcomeResin && level->welcomeStone ? 2
                                 : level->welcomeActive                       ? 1
                                                                              : 0;
        snapshot.quests.push_back({"welcome-light",
                                   "마을의 첫 불빛",
                                   level->welcomeComplete ? "완료"
                                   : level->welcomeActive ? "진행 중"
                                                          : "박박사 학습 완료 후 자동 시작",
                                   std::to_string(welcomeStage),
                                   "박박사 학습 완료|수지·햇돌 채집|브루노에게 전달|광장 E 점등|완료",
                                   std::string("수지 ") + (level->welcomeResin ? "완료" : "미획득") +
                                       " / 햇돌 " + (level->welcomeStone ? "완료" : "미획득"),
                                   "광장 점등 / 공동체 신뢰 / 자유 생활",
                                   "FirstLevel (통합 맵)",
                                   "학습 과정에 연속 진행"});
        const int herbs =
            static_cast<int>(std::count(level->herbsCollected.begin(), level->herbsCollected.end(), true));
        const int herbStage = level->errandActive ? (herbs == 3 ? 2 : 1) : 0;
        snapshot.quests.push_back({"herb-errand",
                                   "이웃을 위한 약초",
                                   level->intro.Active() || (level->welcomeActive && !level->welcomeComplete)
                                       ? "첫 불빛 완료 이후"
                                   : level->errandActive ? "진행 중"
                                                         : "수락 가능",
                                   std::to_string(herbStage),
                                   "피프에게 수락|약초 3곳 수집|피프에게 보고",
                                   "활성 의뢰 약초 " + std::to_string(level->errandActive ? herbs : 0) +
                                       "/3 · 완료 " + std::to_string(level->errandsCompleted) + "회",
                                   "보고 시 EXP 80 / 금화 6 / 회복약 1 · 3회마다 부적 (한도 5)",
                                   "FirstLevel::Interact",
                                   "반복 의뢰"});
        const int guardStage = level->guardCompleted          ? 4
                               : level->GuardCleared()        ? 3
                               : level->guardActive           ? 2
                               : level->errandsCompleted >= 3 ? 1
                                                              : 0;
        snapshot.quests.push_back(
            {"forest-guard",
             "선택 숲길 의뢰",
             level->intro.Active() || (level->welcomeActive && !level->welcomeComplete) ? "첫 불빛 완료 이후"
             : level->guardCompleted                                                    ? "완료·보상 지급"
             : level->GuardCleared()                                                    ? "보고 대기"
             : level->guardActive                                                       ? "진행 중"
                                                                                        : "미수락",
             std::to_string(guardStage),
             "생활 의뢰 3회|피프 앞에서 F 수락|침입자 2명 처치|피프에게 E 보고|완료·보상 지급",
             "생활 의뢰 3회 이후 선택 가능",
             "보고 시 EXP 80 / 금화 12 · 처치 보상 별도",
             "FirstLevel::Interact / AcceptGuardMission",
             "일회성 의뢰"});
    }
    else
    {
        const int stage = world.complete                     ? 4
                          : world.repaired                   ? 3
                          : world.hasResin && world.hasStone ? 2
                          : world.accepted                   ? 1
                                                             : 0;
        snapshot.quests.push_back({"welcome-light",
                                   "마을의 첫 불빛",
                                   world.complete   ? "완료"
                                   : world.accepted ? "진행 중"
                                                    : "미수락",
                                   std::to_string(stage),
                                   "피프에게 수락|수지·햇돌 수집|브루노에게 수리|등불 E 점등|완료",
                                   "수지와 햇돌 수집 후 브루노에게 전달",
                                   "등불 점등 / 신뢰 관계 / 완료 연출",
                                   "World::Interact",
                                   "튜토리얼 의뢰"});
    }
    snapshot.story.push_back({"현재 모드", level ? "첫 레벨" : "튜토리얼"});
    snapshot.story.push_back({"현재 목표", level ? level->Objective() : world.Objective()});
    snapshot.story.push_back({"게임 상태", world.paused ? "일시정지" : "진행 중"});
    if (level)
    {
        snapshot.quests.insert(
            snapshot.quests.begin(),
            {"starting-tutorial",
             level->intro.survivalMode ? "생존의 첫날 · 주민 의뢰는 선택"
                                       : "박박사와 함께 · 가시울의 첫 하루",
             level->intro.Active() ? (level->intro.speaking ? "설명 확인 대기" : "진행 중") : "완료",
             std::to_string(std::min(level->intro.StageCount() - 1, level->intro.stage)),
             level->intro.survivalMode
                 ? "생존 안내 확인"
                 : "새로운 이웃|꼬리·도구 채집|도구 제작|도구 채집|방한복|대화·선물|인간 교감·귀환|마무리",
             level->intro.Active() ? level->intro.Progress() : "전체 단계 완료",
             level->intro.survivalMode ? "기초 생존 제작/거점 접근 · 주민 보상은 별도"
                                       : "채집 EXP/아이템 · 첫 대화 호감도 +5 · 선물 +5 · 자유 생활 해금",
             "StartingTutorial / FirstLevel",
             "새 게임 시작 시 자동 진행"});
        snapshot.story.push_back(
            {"박박사 안내", level->intro.Active() ? level->intro.Explanation() : "시작 튜토리얼 완료"});
        snapshot.story.push_back({"시작 미션", level->intro.Title()});
        snapshot.story.push_back({"진행량", level->intro.Progress()});
        snapshot.story.push_back(
            {"튜토리얼 기후",
             level->intro.stage == 4 ? "국소 한기 −8°C (달력 기후와 분리)" : "기본/학습 보호 기후"});
    }
    if (level)
    {
        snapshot.story.push_back({"생활 의뢰 완료", std::to_string(level->errandsCompleted) + "회"});
        snapshot.story.push_back({"약초 의뢰", level->errandActive ? "진행 중" : "미수락"});
        snapshot.story.push_back(
            {"현재 의뢰 약초",
             level->errandActive
                 ? std::to_string(
                       std::count(level->herbsCollected.begin(), level->herbsCollected.end(), true)) +
                       "/3"
                 : "—"});
        snapshot.story.push_back({"숲길 의뢰",
                                  level->guardCompleted          ? "보고 완료"
                                  : level->GuardCleared()        ? "처치 완료 / 보고 대기"
                                  : level->guardActive           ? "진행 중"
                                  : level->errandsCompleted >= 3 ? "수락 가능"
                                                                 : "생활 의뢰 3회 필요"});
        snapshot.story.push_back({"성장 목표",
                                  level->stats.level >= 5
                                      ? "레벨 5 달성"
                                      : "레벨 " + std::to_string(level->stats.level) + " / 목표 5"});
        snapshot.story.push_back({"현재 안내", level->noticeTimer > 0 ? level->notice : "—"});
        const char* names[] = {"토끼", "곰", "여우", "부엉이", "기린"};
        const auto& time = TimeWeatherManager::Instance().State();
        snapshot.story.push_back({"계절", TimeWeatherManager::SeasonName(time.season)});
        for (size_t i = 0; i < residents.size() && i < level->animals.size(); ++i)
        {
            const auto& animal = level->animals[i];
            const unsigned species = static_cast<unsigned>(animal.species);
            snapshot.relationships.push_back(
                {revision + "resident/" + std::to_string(i),
                 residents[i].name ? residents[i].name : "주민",
                 species < 5 ? names[species] : "미확인",
                 animal.house >= 0 ? "집 " + std::to_string(animal.house + 1) : "미배정",
                 std::to_string(animal.affection) + "/100",
                 animal.affection >= 100 ? "최대 호감도"
                 : animal.Active(time)   ? "선물 활동 시간"
                                         : "비활동 시간",
                 animal.RewardName(),
                 species == 4                           ? "보상 미설정"
                 : level->stats.HasAnimalTrait(species) ? "해금됨 (종족 공유)"
                                                        : "미해금"});
        }
    }
    else
    {
        snapshot.story.push_back({"환영등 의뢰",
                                  world.complete   ? "완료"
                                  : world.repaired ? "수리 완료"
                                  : world.accepted ? "수락 / 재료 수집"
                                                   : "미수락"});
        snapshot.story.push_back({"수지", world.hasResin ? "획득" : "미획득"});
        snapshot.story.push_back({"돌", world.hasStone ? "획득" : "미획득"});
        snapshot.story.push_back({"대화 상대", world.dialogue.empty() ? "—" : world.speaker});
        snapshot.story.push_back({"현재 대화", world.dialogue.empty() ? "—" : world.dialogue});
    }
    snapshot.villages.push_back({"central-village", u8"중앙 마을", world.paused ? "paused" : "running"});
    for (std::size_t index = 0; index < residents.size(); ++index)
    {
        const std::string id = "resident/" + std::to_string(index);
        if (!world.ActorActive(id))
        {
            continue;
        }
        const auto& resident = residents[index];
        snapshot.entities.push_back({revision + id,
                                     resident.name ? resident.name : "resident",
                                     world.paused ? "paused" : (resident.wander ? "wandering" : "idle"),
                                     "central-village",
                                     false,
                                     {resident.position.x, resident.position.y, resident.position.z}});
    }
    if (level)
    {
        for (std::size_t index = 0; index < level->enemies.size(); ++index)
        {
            const std::string id = "monster/" + std::to_string(index);
            const auto& enemy = level->enemies[index];
            if (enemy.health > 0 && world.ActorActive(id))
            {
                // Legacy encounters have no explicit AI state; do not invent one.
                snapshot.entities.push_back(
                    {revision + id,
                     u8"의뢰 몬스터",
                     world.paused ? "paused" : "alive",
                     "",
                     true,
                     {enemy.actor.position.x, enemy.actor.position.y, enemy.actor.position.z}});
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
                const bool hunter = human.role == HumanRole::Hunter;
                snapshot.entities.push_back(
                    {human.id,
                     human.species == MonsterSpecies::Scorpion  ? u8"전갈 몬스터"
                     : human.species == MonsterSpecies::Pillbug ? u8"콩벌레 몬스터"
                                                                : u8"벌 몬스터",
                     world.paused ? "paused" : HumanStateName(human.state),
                     "",
                     hunter,
                     {human.position.x, human.position.y, human.position.z}});
            }
        }
    }
    else
    {
        for (std::size_t index = 0; index < world.monsters.size(); ++index)
        {
            const std::string id = "monster/" + std::to_string(index);
            if (world.ActorActive(id))
            {
                snapshot.entities.push_back({revision + id,
                                             u8"튜토리얼 몬스터",
                                             world.paused ? "paused" : "alive",
                                             "",
                                             true,
                                             {world.monsters[index].position.x,
                                              world.monsters[index].position.y,
                                              world.monsters[index].position.z}});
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
    enabled = server.Start(8765, html);
    if (!enabled && !html.empty())
    {
        std::cerr << "[monitor] HTML/server initialization failed: " << server.LastError()
                  << "; retrying without HTML hosting.\n";
        enabled = server.Start(8765);
    }
    if (!enabled)
    {
        std::cerr << "[monitor] Disabled: " << server.LastError() << '\n';
        return;
    }
    nextPublish = std::chrono::steady_clock::now();
    std::cout << "\n[monitor] Dashboard: http://127.0.0.1:8765/\n"
              << "[monitor] Token: " << server.Token() << "\n"
              << "[monitor] Paste this token into the dashboard. SG_MONITOR=0 disables monitoring.\n"
              << std::flush;
}

void GameMonitor::Update(const World& world)
{
    const auto now = std::chrono::steady_clock::now();
    if (!enabled || now < nextPublish)
    {
        return;
    }
    nextPublish = now + std::chrono::milliseconds(500);
    try
    {
        const auto snapshot = Collect(world);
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
