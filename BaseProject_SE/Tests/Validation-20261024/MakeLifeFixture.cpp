#include "FirstLevel.h"
#include "GameManager.h"
#include "SaveSystem.h"
#include <cassert>
#include <cstdio>
#include <memory>
using namespace tutorial;
int main()
{
    float bestScore = -1000;
    Vec3 bestSite;
    unsigned bestSeed = 0;
    for (unsigned seed = 42; seed < 49; ++seed)
    {
        auto world = std::make_unique<World>();
        world->StartFirstLevel(seed);
        auto& level = *world->firstLevel;
        level.EnableBaseCamp();
        level.EnableSettlements();
        world->SynchronizeScene(false);
        const auto root = world->scene.Find("actors")->Id();
        for (int i = 0; i < 70; ++i)
            level.infiniteWorld.Update({0,0,0}, world->scene, root);
        std::vector<const HumanNPC*> mobs;
        for (const auto& c : level.infiniteWorld.Chunks())
            for (const auto& m : c.second.humans)
                if (m.role == HumanRole::Hunter)
                    mobs.push_back(&m);
        const Vec3 sites[] = {{-46,0,0},{46,0,0},{0,0,46},{0,0,-46},{-46,0,30},{46,0,30},
                              {-46,0,-30},{46,0,-30},{30,0,46},{30,0,-46},{-30,0,46},{-30,0,-46}};
        for (auto p : sites)
        {
            if (!world->CanWalk(p))
                continue;
            float score = 0;
            for (size_t i=0; i<level.animals.size(); ++i)
                if (level.animals[i].hasHabitat && Distance(p,level.residents[i].home) < 37)
                    score += .4f;
            for (size_t i = 0; i < mobs.size(); ++i)
            {
                if (Distance(p,mobs[i]->home) > 42)
                    continue;
                score += .8f;
                for (size_t j = i + 1; j < mobs.size(); ++j)
                    if (mobs[i]->species != mobs[j]->species && Distance(p,mobs[j]->home) < 42)
                        score += std::max(0.f,(33.f-Distance(mobs[i]->home,mobs[j]->home))*.3f);
            }
            if (score > bestScore) { bestScore=score; bestSite=p; bestSeed=seed; }
        }
    }
    assert(bestSeed);
    auto& game = GameManager::Instance();
    game.Initialize(bestSeed);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    level.baseTutorial = {};
    level.intro.stage = level.intro.StageCount();
    level.intro.speaking = false;
    world.player = world.camera = bestSite;
    assert(TimeWeatherManager::Instance().Configure({36,3},bestSeed));
    std::printf("seed %u observation %.0f, %.0f score %.2f\n",bestSeed,bestSite.x,bestSite.z,bestScore);
    std::string error;
    assert(SaveSystem::WriteFile(L"..\\..\\x64\\LifeBaseline\\Saves\\slot-1.sav", world, error));
}
