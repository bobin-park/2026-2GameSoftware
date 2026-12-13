#include "FirstLevel.h"
#include "GameManager.h"
#include "SaveSystem.h"
#include <cstdio>
#include <cstdlib>
using namespace tutorial;
void setup(unsigned seed, Vec3 site)
{
    auto& game = GameManager::Instance();
    game.Initialize(seed);
    auto& w = game.GetWorld();
    w.firstLevel->baseTutorial.stage = BaseTutorialStage::Complete;
    w.firstLevel->intro.stage = w.firstLevel->intro.StageCount();
    w.firstLevel->intro.speaking = false;
    w.player = w.camera = site;
    TimeWeatherManager::Instance().Configure({36,3},seed);
}
int main()
{
    auto& game = GameManager::Instance();
    const Vec3 sites[] = {{-46,0,-30},{-30,0,-46},{-46,0,0},{0,0,-46},{46,0,0},{0,0,46},{46,0,30},{30,0,46}};
    for (unsigned seed=110;seed<160;++seed) for(auto site:sites)
    {
        setup(seed,site);
        auto& w=game.GetWorld();
        auto& level=*w.firstLevel;
        if (!level.CanWalk(site)) continue;
        Input input{};
        bool dead=false, leveled=false, met=false;
        for(int frame=0;frame<36*60*5;++frame)
        {
            game.Update(1.f/60.f,input);
            if(frame%60!=0)continue;
            for(const auto& e:level.MonitorEvents())
            {
                met |= e.detail.find("몬스터에 맞서는 중")!=std::string::npos; dead |= e.detail.find("몬스터에게 사망")!=std::string::npos;
                leveled |= std::string(e.category)=="monster-growth" &&
                    e.detail.find("전투 승리")!=std::string::npos && e.detail.find("레벨 2")!=std::string::npos;
            }
            if(dead && leveled)break;
        }
        if(dead)
        {
            std::printf("FOUND %u %.1f %.1f level2=%d\n",seed,site.x,site.z,leveled);
            for(const auto& e:level.MonitorEvents())
                if(e.detail.find("사망")!=std::string::npos || e.detail.find("전투 승리")!=std::string::npos)
                    std::printf("%s|%s|%s\n",e.category,e.label.c_str(),e.detail.c_str());
            setup(seed,site);
            std::string error;
            if(!SaveSystem::WriteFile(L"..\\..\\x64\\NaturalFight\\Saves\\slot-1.sav",game.GetWorld(),error))
                return 2;
            return 0;
        }
        std::printf("scan %u %.0f %.0f met=%d\n",seed,site.x,site.z,met);
        std::fflush(stdout);
    }
    return 1;
}


