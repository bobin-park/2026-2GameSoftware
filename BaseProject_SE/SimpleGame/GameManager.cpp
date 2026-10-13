#include "stdafx.h"
#include "GameManager.h"
#include "TutorialWorld.h"
#include "TimeWeatherManager.h"
#include "FirstLevel.h"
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
    bool wasPaused = world->paused;
    world->Update(seconds, input);
    if (!wasPaused && !world->paused && (!world->firstLevel || !world->firstLevel->intro.speaking))
        TimeWeatherManager::Instance().Update(seconds);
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
