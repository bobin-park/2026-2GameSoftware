#include "FirstLevel.h"
#include <iostream>
using namespace tutorial;
int main() {
    int missing[6]{};
    for (unsigned seed=1;seed<=128;++seed) {
        World world;
        world.StartFirstLevel(seed);
        int counts[6]{};
        int sites[3]{};
        const auto& level=*world.firstLevel;
        for (auto const& animal: level.animals) if(animal.hasHabitat) ++counts[static_cast<int>(animal.species)];
        for (int i=0;i<FirstLevel::CellCount;++i) {
           auto point=level.CellCenter(i);
           if (level.cells[i]==0 && Distance(point,{})>=12.f && level.CanWalk(point))
             ++sites[static_cast<int>(level.groundBiomes[i])];
        }
        for(int s:{0,1,3,5}) if(!counts[s]) { ++missing[s]; std::cout<<seed<<" absent "<<s<<" sites "<<sites[0]<<","<<sites[1]<<","<<sites[2]<<"\n"; }
    }
    for(int s:{0,1,3,5}) std::cout<<s<<" missing "<<missing[s]<<"\n";
}
