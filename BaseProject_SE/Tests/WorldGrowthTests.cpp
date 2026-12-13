#include "../SimpleGame/InfiniteWorldManager.h"
#include <cassert>
using namespace tutorial;
int main()
{
    InfiniteWorldManager manager;
    SceneGraph graph;
    auto root = graph.Create("actors").Id();
    manager.Reset(42);
    manager.SetResidentBaseline(90);
    auto visit = [&](Vec3 position, double days, int xp) {
        for (int i = 0; i < 40; ++i)
            manager.Update(position, graph, root, Season::Spring,
                days * TimeWeatherManager::Instance().Settings().secondsPerDay);
        int residents = 0, monsters = 0;
        for (const auto& chunk : manager.Chunks())
            for (const auto& actor : chunk.second.humans) {
                assert(actor.growth.experience >= xp);
                assert(actor.health == actor.MaxHealth());
                actor.role == HumanRole::Civilian ? ++residents : ++monsters;
            }
        assert(residents && monsters);
    };
    visit({-160,0,-160}, 2, 90);
    visit({320,0,320}, 20, 160);
    visit({-160,0,-160}, 20, 160);
}
