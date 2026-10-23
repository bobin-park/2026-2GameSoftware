#include "stdafx.h"
#include "GameManager.h"
#include "TutorialWorld.h"
#include "TimeWeatherManager.h"
#include "FirstLevel.h"
#include "SaveSystem.h"
#include <cmath>
#include <stdexcept>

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
    TimeWeatherManager::Instance().Reset();
}

void GameManager::Update(float seconds, Input& input)
{
    if (!world || !std::isfinite(seconds) || seconds < 0)
        return;
    if (world->paused && (input.pressed['s'] || input.pressed['l']))
    {
        const bool saving = input.pressed['s'];
        std::string message;
        const bool success = saving ? Save(message) : Load(message);
        if (world->firstLevel)
        {
            world->firstLevel->notice = success ? (saving ? "저장 완료 · 이전 저장은 .bak에 보관됩니다."
                                                          : "불러오기 완료 · ESC로 계속하세요.")
                                                : message;
            world->firstLevel->noticeTimer = 8;
        }
        input.Clear();
        return;
    }
    bool wasPaused = world->paused;
    world->Update(seconds, input);
    if (!wasPaused && !world->paused && (!world->firstLevel || !world->firstLevel->intro.speaking))
        TimeWeatherManager::Instance().Update(seconds);
}

bool GameManager::Save(std::string& error, const std::wstring& path)
{
    if (!world)
    {
        error = "저장할 게임이 없습니다.";
        return false;
    }
    return SaveSystem::WriteFile(path.empty() ? SaveSystem::DefaultPath() : path, *world, error);
}

bool GameManager::Load(std::string& error, const std::wstring& path)
{
    TimeWeatherSettings settings;
    double seconds = 0;
    auto next =
        SaveSystem::ReadFile(path.empty() ? SaveSystem::DefaultPath() : path, settings, seconds, error);
    if (!next)
    {
        return false;
    }
    try
    {
        SaveSystem::RebuildScene(*next, world ? world->sceneRevision + 1 : 1);
    }
    catch (...)
    {
        error = "저장 월드를 구성하지 못했습니다. 현재 게임은 유지됩니다.";
        return false;
    }
    if (!TimeWeatherManager::Instance().Restore(settings, seconds))
    {
        error = "저장된 시간을 복원할 수 없습니다. 현재 게임은 유지됩니다.";
        return false;
    }
    world = std::move(next);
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
