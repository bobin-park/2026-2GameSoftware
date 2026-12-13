#include "FirstLevel.h"
#include "GameManager.h"
#include "SaveSystem.h"
#include <cassert>
#include <cstdio>
using namespace tutorial;
int main()
{
    auto& game = GameManager::Instance();
    game.Initialize(42);
    auto& world = game.GetWorld();
    auto& level = *world.firstLevel;
    level.baseTutorial = {};
    level.intro.stage = level.intro.StageCount();
    level.intro.speaking = false;
    assert(level.inventory.Add(ResourceItem::Pickaxe, 1));
    for (int i = 0; i < level.inventory.OrdinaryCapacity(); ++i)
        if (level.inventory.At(i).item == ResourceItem::Pickaxe)
            assert(level.inventory.Select(0, i));
    const auto rock = level.resources.back().position;
    world.player = world.camera = rock + Vec3{0, 0, -2.3f};
    level.stats.AddExperience(50);
    std::string error;
    assert(SaveSystem::WriteFile(L"..\\..\\x64\\ProgressionValidation\\harvest.sav", world, error));
    world.player = world.camera = {-160, 0, -160};
    world.SynchronizeScene(false);
    auto& stream = level.infiniteWorld;
    const auto root = world.scene.Find("actors")->Id();
    for (int i = 0; i < 32; ++i)
        stream.Update(world.player, world.scene, root);
    for (const auto& chunk : stream.Chunks())
        for (const auto& npc : chunk.second.humans)
        {
            if (npc.role != HumanRole::Hunter || !world.ActorActive(npc.id) || npc.health < 2)
                continue;
            for (const auto offset : {Vec3{0, 0, -2.3f}, Vec3{0, 0, 2.3f}, Vec3{2.3f, 0, 0}, Vec3{-2.3f, 0, 0}})
            {
                const auto site = npc.position + offset;
                if (!world.CanWalk(site) || !level.ClearSegment(site,npc.position))
                    continue;
                world.player = world.camera = site;
                level.stats.experience = level.stats.totalExperience = 30;
                assert(!stream.DamageMonster(npc.id, npc.health - 1, world.scene));
                assert(SaveSystem::WriteFile(L"..\\..\\x64\\ProgressionValidation\\hunt.sav", world, error));
                std::printf("hunt site %.2f %.2f monster %.2f %.2f\n",site.x,site.z,npc.position.x,npc.position.z);
                return 0;
            }
        }
    return 1;
}
