#include "FirstLevel.h"
#include "GameManager.h"
#include <cstdio>
#include <set>
using namespace tutorial;
int main()
{
    constexpr unsigned seed = 47;
    auto& game = GameManager::Instance();
    game.Initialize(seed);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    level.baseTutorial = {};
    level.intro.stage = level.intro.StageCount();
    level.intro.speaking = false;
    world.player = world.camera = {-30,0,-46};
    Input idle{};
    std::set<std::string> seen;
    const auto collect = [&]
    {
        for (const auto& event : level.MonitorEvents())
        {
            if (std::string(event.category) != "resident-growth" && std::string(event.category) != "monster-growth" &&
                std::string(event.category) != "resident-life") continue;
            const auto key = std::string(event.category) + "|" + event.label + "|" + event.detail;
            if (seen.insert(key).second) std::puts(key.c_str());
        }
        std::fflush(stdout);
    };
    for (int frame = 0; frame < 5*480*60; ++frame)
    {
        game.Update(1.f/60.f,idle);
        if (frame % 240 == 0) collect();
    }
    collect();
    std::printf("SIM_END day=%u elapsed=%.2f\n",TimeWeatherManager::Instance().State().dayOfYear+1,world.elapsed);
}
