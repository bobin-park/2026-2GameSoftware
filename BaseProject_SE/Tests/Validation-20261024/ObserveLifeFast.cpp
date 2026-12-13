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
    TimeWeatherManager::Instance().Configure({36,3}, seed); Input idle{};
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
    for (int frame = 0; frame < 5*36*60; ++frame)
    {
        game.Update(1.f/60.f,idle);
        if (frame % 1080 == 0)
        {
            collect();
            std::printf("LOC day=%u player=(%.1f,%.1f) hp=%d elapsed=%.1f\n",
                TimeWeatherManager::Instance().State().dayOfYear + 1, world.player.x, world.player.z,level.stats.health,world.elapsed);
            for (const auto& chunk : level.infiniteWorld.Chunks())
                for (const auto& mob : chunk.second.humans)
                    if (mob.role == HumanRole::Hunter && Distance(mob.home,world.player) <= 50)
                        std::printf("MOB %s hp=%d xp=%lld field=%d state=%d pos=(%.1f,%.1f) goal=(%.1f,%.1f) active=%d\n",
                            mob.id.c_str(),mob.health,(long long)mob.growth.experience,(int)mob.lastForageDay,
                            (int)mob.state,mob.position.x,mob.position.z,mob.goal.x,mob.goal.z,world.ActorActive(mob.id));
        }
    }
    collect();
    std::printf("SIM_END day=%u elapsed=%.2f\n",TimeWeatherManager::Instance().State().dayOfYear+1,world.elapsed);
}

