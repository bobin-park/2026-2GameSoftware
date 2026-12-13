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
    setup(47,{-30,0,-46});
    std::string error;
    return SaveSystem::WriteFile(L"..\\..\\x64\\NaturalFight\\Saves\\watch.sav",GameManager::Instance().GetWorld(),error) ? 0 : 1;
}
