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
#ifndef NDEBUG
    const bool nextSeason = input.pressed[Input::DebugNextSeason];
    const bool toggleDayNight = input.pressed[Input::DebugToggleDayNight];
    const bool nextWeather = input.pressed[Input::DebugNextWeather];
#endif
    world->Update(seconds, input);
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
        if (stage == BaseTutorialStage::NightExploration || stage == BaseTutorialStage::Greeting)
        {
            const double hour = stage == BaseTutorialStage::NightExploration ? 20.0 : 8.0;
            const double difference = hour - clock.State().hour;
            if (std::abs(difference) > .00001)
            {
                const double forward = difference < 0 ? difference + 24.0 : difference;
                clock.Update(forward * clock.Settings().secondsPerDay / 24.0);
            }
        }
        else
        {
            clock.Update(seconds);
        }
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
