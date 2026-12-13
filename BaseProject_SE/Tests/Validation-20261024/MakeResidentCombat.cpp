#include "FirstLevel.h"
#include "SaveSystem.h"
#include <cassert>
#include <cstdio>
#include <memory>
using namespace tutorial;
int main()
{
    for (unsigned seed = 42; seed < 170; ++seed)
    {
        auto world = std::make_unique<World>();
        world->StartFirstLevel(seed);
        auto& level = *world->firstLevel;
        level.EnableBaseCamp();
        level.EnableSettlements();
        level.infiniteWorld.SetTutorialGuidance(false);
        level.intro.stage = level.intro.StageCount();
        level.intro.speaking = false;
        world->SynchronizeScene(false);
        const auto root = world->scene.Find("actors")->Id();
        for (int i = 0; i < 40; ++i)
            level.infiniteWorld.Update({},world->scene,root);
        for (const auto& chunk : level.infiniteWorld.Chunks())
            for (const auto& mob : chunk.second.humans)
            {
                if (mob.role != HumanRole::Hunter || !world->ActorActive(mob.id))
                    continue;
                for (int cell = 0; cell < FirstLevel::CellCount; ++cell)
                {
                    const Vec3 site = level.CellCenter(cell);
                    const float gap = Distance(site,mob.position);
                    if (gap > 17.f || level.groundBiomes[cell] != Biome::Forest ||
                        level.cells[cell] != 0 || !level.CanWalk(site) ||
                        !level.ClearSegment(site,mob.position))
                        continue;
                    for (int i = 0; i < FirstLevel::CellCount; ++i)
                    {
                        const Vec3 observer = level.CellCenter(i);
                        const float distance = Distance(observer,site);
                        if (distance < 18 || distance > 22 || !level.CanWalk(observer))
                            continue;
                        for (size_t bear = 0; bear < level.animals.size(); ++bear)
                        {
                            auto& animal = level.animals[bear];
                            if (animal.species != AnimalSpecies::Bear || !animal.hasHabitat)
                                continue;
                            animal.hasAppeared = true;
                            animal.schedule = ResidentSchedule::Outdoors;
                            level.residents[bear].position = site;
                            world->player = world->camera = observer;
                            TimeWeatherManager::Instance().Configure({36,3},seed);
                            std::string error;
                            assert(SaveSystem::WriteFile(L"..\\..\\x64\\LifeTuned\\resident-combat.sav",*world,error));
                            std::printf("seed %u resident %zu gap %.2f observer %.2f %.2f\n",seed,bear,gap,observer.x,observer.z);
                            return 0;
                        }
                    }
                }
            }
    }
    return 1;
}
