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
        player.defense = stats.Defense();
        player.temperature = stats.Temperature();
    }
    snapshot.worldId = level ? "first-level/" + std::to_string(level->seed) : "tutorial";
    snapshot.channelId = "single-player-local";
    const std::string revision = "scene/" + std::to_string(world.sceneRevision) + "/";
    const auto& residents = level ? level->residents : world.residents;
    snapshot.story.push_back({"현재 모드", level ? "첫 레벨" : "튜토리얼"});
    snapshot.story.push_back({"현재 목표", level ? level->Objective() : world.Objective()});
    snapshot.story.push_back({"게임 상태", world.paused ? "일시정지" : "진행 중"});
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
        const char* names[] = {"토끼", "곰", "여우", "부엉이"};
        const auto& time = TimeWeatherManager::Instance().State();
        snapshot.story.push_back({"계절", TimeWeatherManager::SeasonName(time.season)});
        for (size_t i = 0; i < residents.size() && i < level->animals.size(); ++i)
        {
            const auto& animal = level->animals[i];
            const unsigned species = static_cast<unsigned>(animal.species);
            snapshot.relationships.push_back(
                {revision + "resident/" + std::to_string(i),
                 residents[i].name ? residents[i].name : "주민",
                 species < 4 ? names[species] : "미확인",
                 animal.house >= 0 ? "집 " + std::to_string(animal.house + 1) : "미배정",
                 std::to_string(animal.affection) + "/100",
                 animal.affection >= 100 ? "최대 호감도"
                 : animal.Active(time)   ? "선물 활동 시간"
                                         : "비활동 시간",
                 animal.RewardName(),
                 level->stats.HasAnimalTrait(species) ? "해금됨 (종족 공유)" : "미해금"});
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
                snapshot.entities.push_back({human.id,
                                             hunter ? u8"사냥꾼" : u8"탐험지 인간 주민",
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
