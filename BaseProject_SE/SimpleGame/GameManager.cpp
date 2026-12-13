#include "stdafx.h"
#include "GameManager.h"
#include "TutorialWorld.h"
#include "TimeWeatherManager.h"
#include "FirstLevel.h"
#include "SaveSystem.h"
#include <cmath>
#include <stdexcept>
#include <cstdlib>
#include <chrono>

namespace tutorial
{
GameManager& GameManager::Instance()
{
    static GameManager manager;
    return manager;
}

GameManager::GameManager() = default;
GameManager::~GameManager() = default;

void GameManager::Initialize(std::uint32_t seed)
{
    auto next = std::make_unique<World>();
    next->StartFirstLevel(seed);
    world = std::move(next);
    TimeWeatherManager::Instance().Configure(TimeWeatherSettings{}, seed);
#ifndef NDEBUG
    debugClockStage = -1;
    // Explicit opt-in for manual prototype QA; normal games and loading are unchanged.
    char* bossPreview = nullptr;
    size_t bossPreviewLength = 0;
    const bool bossPreviewEnabled = _dupenv_s(&bossPreview, &bossPreviewLength, "SG_GRIZZLY_PREVIEW") == 0 &&
                                    bossPreviewLength == 2 && bossPreview && bossPreview[0] == '1';
    std::free(bossPreview);
    if (bossPreviewEnabled)
    {
        auto& level = *world->firstLevel;
        level.intro.stage = 8;
        level.intro.speaking = false;
        const auto settings = TimeWeatherManager::Instance().Settings();
        TimeWeatherManager::Instance().Restore(settings,
                                               settings.secondsPerDay *
                                                   (settings.daysPerSeason * 3.0 + 1.0 / 3.0));
        world->player = world->camera = GrizzlyBoss::Home(level.seed) + Vec3{0, 0, -7};
        level.inventory.Add(ResourceItem::WinterCoat, 1);
        level.inventory.Add(ResourceItem::TrailRation, 4);
        for (int i = 0; i < Inventory::Capacity; ++i)
        {
            if (level.inventory.At(i).item == ResourceItem::WinterCoat)
            {
                level.inventory.Select(i / 8, i % 8);
                level.inventory.Select(0, 0);
                break;
            }
        }
        level.notice = "[개발자 보스 시험] 겨울/굴 근처 시작 · 표식에서 R 두 번 · 클릭으로 공격";
        level.noticeTimer = 12;
        world->SynchronizeScene(false);
        return;
    }
#endif
    world->firstLevel->EnableBaseCamp();
    world->firstLevel->EnableSettlements();
    world->firstLevel->SeedLooseSupplies();
    world->firstLevel->StartBaseTutorial();
    world->player = world->camera = FirstLevel::BaseCampCenter();
}

void GameManager::Update(float seconds, Input& input)
{
    if (!world || !std::isfinite(seconds) || seconds < 0)
        return;
    if (world->paused && input.pressed['s'])
    {
        std::string message;
        const bool success = Save(message);
        if (world->firstLevel)
        {
            world->firstLevel->notice = success ? "저장 완료 · 이전 저장은 .bak에 보관됩니다." : message;
            world->firstLevel->noticeTimer = 8;
        }
        input.Clear();
        return;
    }
    bool wasPaused = world->paused;
    const bool wasOnFirstExploration =
        world->firstLevel && world->firstLevel->baseTutorial.stage == BaseTutorialStage::NightExploration;
#ifndef NDEBUG
    const bool spawnBoss = input.pressed[Input::DebugSpawnBoss];
    const bool nextSeason = input.pressed[Input::DebugNextSeason];
    const bool toggleDayNight = input.pressed[Input::DebugToggleDayNight];
    const bool nextWeather = input.pressed[Input::DebugNextWeather];
    const bool raiseWorldLevels = input.pressed[Input::DebugRaiseWorldLevels];
    const bool raiseSettlementLevels = input.pressed[Input::DebugRaiseSettlementLevels];
#endif
    world->Update(seconds, input);
#ifndef NDEBUG
    if (raiseSettlementLevels && !world->paused && world->firstLevel)
    {
        auto& level = *world->firstLevel;
        for (auto& village : level.settlements)
        {
            village.funds.GrantDebugLevels();
        }
        level.infiniteWorld.GrantVillageDebugLevels(world->scene);
        level.RefreshSettlementArrivals();
        world->SynchronizeScene(false);
        level.notice = "[F10] 모든 마을 레벨 +5 · 시설 해금";
        level.noticeTimer = 3.f;
    }
    if (raiseWorldLevels && !world->paused && world->firstLevel)
    {
        constexpr int minimumLevel = 15;
        auto& level = *world->firstLevel;
        for (size_t i = 0; i < level.animals.size(); ++i)
        {
            auto& resident = level.animals[i];
            const int previousMax = level.ResidentMaxVitality(i);
            resident.growth.EnsureLevel(minimumLevel);
            if (resident.vitality > 0)
            {
                resident.vitality = WorldDevelopment::AdjustResidentHealth(
                    resident.vitality, previousMax, level.ResidentMaxVitality(i));
            }
        }
        level.infiniteWorld.RaiseDebugActorLevels(minimumLevel);
        for (auto& enemy : level.enemies)
        {
            const int increase = std::max(0, minimumLevel - enemy.level);
            enemy.level += increase;
            enemy.maxHealth += increase * 6;
            if (enemy.health > 0)
            {
                enemy.health += increase * 6;
            }
        }
        level.grizzly.EnsureLevel(minimumLevel);
        level.notice = "[F9] 월드 NPC·몬스터 최소 15레벨";
        level.noticeTimer = 3.f;
    }
    if (spawnBoss && !world->paused && world->firstLevel && world->firstLevel->stats.health > 0)
    {
        if (const auto* name = world->firstLevel->infiniteWorld.SpawnDebugBoss(world->player, world->scene))
        {
            world->firstLevel->notice = std::string("[F5] 테스트 소환 · ") + name;
            world->firstLevel->noticeTimer = 3.f;
        }
    }
#endif
    if (!wasPaused && !world->paused && (!world->firstLevel || !world->firstLevel->intro.speaking))
    {
        auto& clock = TimeWeatherManager::Instance();
        const auto stage = world->firstLevel ? world->firstLevel->baseTutorial.stage
                                            : BaseTutorialStage::Disabled;
#ifndef NDEBUG
        const int currentStage = static_cast<int>(stage);
        if (debugClockStage != currentStage)
        {
            debugClockStage = -1;
        }
        if (toggleDayNight)
        {
            clock.ToggleDebugDayNight();
            debugClockStage = currentStage;
            if (world->firstLevel)
            {
                world->firstLevel->notice = clock.State().isNight ? "[F6] 밤 · 오후 9시" : "[F6] 낮 · 정오";
                world->firstLevel->noticeTimer = 3.f;
            }
            return;
        }
        if (nextSeason)
        {
            clock.AdvanceDebugSeason();
            if (world->firstLevel)
            {
                world->firstLevel->notice = std::string("[F7] 계절 변경 · ") + clock.SeasonName(clock.State().season);
                world->firstLevel->noticeTimer = 3.f;
            }
            return;
        }
        if (nextWeather)
        {
            const bool overridden = clock.CycleDebugWeather();
            if (world->firstLevel)
            {
                world->firstLevel->notice = std::string(overridden ? "[F8] 날씨 변경 · " : "[F8] 자동 날씨 · ") +
                                            clock.WeatherName(clock.State().weather);
                world->firstLevel->noticeTimer = 3.f;
            }
            return;
        }
        if (debugClockStage == currentStage)
        {
            clock.Update(seconds);
            return;
        }
#endif
        if (stage == BaseTutorialStage::Tools || stage == BaseTutorialStage::Meal)
        {
            return;
        }
        if (stage == BaseTutorialStage::NightExploration && !world->firstLevel->baseTutorial.explorationStarted)
        {
            auto& level = *world->firstLevel;
            if (level.InBaseCamp(world->player))
            {
                return;
            }
            level.baseTutorial.explorationStarted = true;
            const double nightStart = std::max(20., clock.State().sunset + .25);
            const double jump = std::max(0., nightStart - clock.State().hour);
            clock.Update(seconds + jump * clock.Settings().secondsPerDay / 24.);
            return;
        }
        if (wasOnFirstExploration && stage == BaseTutorialStage::Greeting && clock.State().isNight)
        {
            const double hour = clock.State().hour;
            const double untilMorning = hour < 8. ? 8. - hour : 32. - hour;
            clock.Update(untilMorning * clock.Settings().secondsPerDay / 24.);
        }
        clock.Update(seconds);
    }
}

static SaveOperation RecordSaveOperation(std::string result)
{
    const auto now = std::chrono::system_clock::now().time_since_epoch();
    return {static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::milliseconds>(now).count()),
            std::move(result)};
}

bool GameManager::Save(std::string& error, const std::wstring& path)
{
    if (!world)
    {
        error = "저장할 게임이 없습니다.";
        lastSave = RecordSaveOperation("실패 · " + error);
        return false;
    }
    const bool success = SaveSystem::WriteFile(path.empty() ? SaveSystem::DefaultPath() : path, *world, error);
    lastSave = RecordSaveOperation(success ? "저장 완료" : "실패 · " + error);
    return success;
}

bool GameManager::Load(std::string& error, const std::wstring& path)
{
    TimeWeatherSettings settings;
    double seconds = 0;
    auto next =
        SaveSystem::ReadFile(path.empty() ? SaveSystem::DefaultPath() : path, settings, seconds, error);
    if (!next)
    {
        lastLoad = RecordSaveOperation("실패 · " + error);
        return false;
    }
    try
    {
        SaveSystem::RebuildScene(*next, world ? world->sceneRevision + 1 : 1);
    }
    catch (...)
    {
        error = "저장 월드를 구성하지 못했습니다. 현재 게임은 유지됩니다.";
        lastLoad = RecordSaveOperation("실패 · " + error);
        return false;
    }
    if (!TimeWeatherManager::Instance().Restore(settings, seconds, next->firstLevel ? next->firstLevel->seed : 0))
    {
        error = "저장된 시간을 복원할 수 없습니다. 현재 게임은 유지됩니다.";
        lastLoad = RecordSaveOperation("실패 · " + error);
        return false;
    }
    world = std::move(next);
    lastLoad = RecordSaveOperation("불러오기 완료");
#ifndef NDEBUG
    debugClockStage = -1;
#endif
    return true;
}

World& GameManager::GetWorld()
{
    if (!world)
        throw std::logic_error("GameManager must be initialized before accessing World");
    return *world;
}

void GameManager::Shutdown()
{
    world.reset();
}
} // namespace tutorial
