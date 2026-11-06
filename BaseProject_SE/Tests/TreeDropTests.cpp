#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/SaveSystem.h"
#include <cassert>

using namespace tutorial;

int main()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    for (const auto& resource : level.resources)
    {
        assert(resource.Item() != ResourceItem::Twig && resource.Item() != ResourceItem::Resin);
    }
    level.resources.clear();
    const Vec3 point{0, .5f, 2};
    level.resources.emplace_back(ResourceItem::Wood, point);
    assert(level.inventory.Add(ResourceItem::Axe, 1));
    for (int i = 0; i < Inventory::Capacity; ++i)
    {
        if (level.inventory.At(i).item == ResourceItem::Axe)
        {
            assert(level.inventory.Select(i / 8, i % 8));
        }
    }
    world.SynchronizeScene(false);
    assert(world.neckAction.StartTailGather(0, "resource/0", point, true));
    level.ResolveNeckHit(world, point, NeckAction::Gather);
    assert(level.loot.empty());
    world.neckAction.Reset();
    assert(world.neckAction.StartTailGather(0, "resource/0", point, true));
    level.ResolveNeckHit(world, point, NeckAction::Gather);
    assert(level.resources[0].Depleted() && level.loot.size() == 2);
    level.ResolveNeckHit(world, point, NeckAction::Gather);
    assert(level.loot.size() == 2);
    world.neckAction.Reset();
    assert(level.loot[0].harvestDrop && !level.loot[0].deathDrop);
    assert(level.loot[0].contents.Count(ResourceItem::Twig) == 2);
    assert(level.loot[1].contents.Count(ResourceItem::Resin) == 1);
    // A legacy standalone node must retain its vector ID but become depleted on load.
    level.resources.emplace_back(ResourceItem::Resin, Vec3{12, .5f, 0});
    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings settings;
    double calendar = 0;
    auto restored = SaveSystem::Decode(bytes, settings, calendar, error);
    assert(restored);
    restored->paused = false;
    auto& copy = *restored->firstLevel;
    assert(copy.resources.size() == 2 && copy.resources[1].Depleted());
    assert(copy.loot.size() == 2 && copy.loot[1].contents.Count(ResourceItem::Resin) == 1);
    Input idle;
    copy.Update(*restored, idle, 121);
    assert(copy.loot.size() == 2);
    restored->player = {0, 0, 0};
    restored->SynchronizeScene(false);
    Input pickup;
    copy.inventory = Inventory{};
    assert(copy.inventory.Add(ResourceItem::Pickaxe, Inventory::Capacity));
    pickup.pressed['e'] = true;
    restored->Update(1.f / 60, pickup);
    assert(copy.loot.size() == 2 && copy.loot[1].contents.Count(ResourceItem::Resin) == 1);
    copy.inventory = Inventory{};
    pickup.pressed['e'] = true;
    restored->Update(1.f / 60, pickup);
    assert(copy.inventory.Count(ResourceItem::Twig) == 2);
    assert(copy.inventory.Count(ResourceItem::Resin) == 1);
    assert(copy.loot.empty());
}
