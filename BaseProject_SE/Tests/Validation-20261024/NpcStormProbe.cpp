#include "FirstLevel.h"
#include <cassert>
#include <iostream>
using namespace tutorial;
int main()
{
    auto& clock = TimeWeatherManager::Instance();
    for (unsigned seed : {1u, 26u, 41u, 124u})
    {
        assert(clock.Restore({24, 1}, 12., seed)); // All three diurnal species are scheduled.
        World world;
        world.StartFirstLevel(seed);
        auto& level=*world.firstLevel;
        level.baseTutorial.stage=BaseTutorialStage::Complete;
        assert(clock.CycleDebugWeather());
        assert(clock.CycleDebugWeather() && clock.State().raining);
        Input input;
        for (int tick=0;tick<60;++tick) world.Update(1.f/60.f,input);
        for (auto type : {AnimalSpecies::Rabbit, AnimalSpecies::Bear, AnimalSpecies::Meerkat})
        {
            bool found=false;
            for (size_t i=0;i<level.animals.size();++i)
                if (level.animals[i].species==type && level.animals[i].schedule==ResidentSchedule::Outdoors &&
                    world.ActorActive("resident/"+std::to_string(i))) found=true;
            assert(found);
        }
    }
    std::cout<<"Rain retains an active resident of every scheduled species.\n";
}
