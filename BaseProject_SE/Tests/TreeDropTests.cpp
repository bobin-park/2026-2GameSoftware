#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/SaveSystem.h"
#include "../SimpleGame/TreeHarvestRewards.h"
#include <cassert>

using namespace tutorial;

void TestStreamTreeDrop()
{
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.intro.stage = 8;
    level.intro.speaking = false;
    world.player = {-100, 0, -100};
    world.SynchronizeScene(false);
    const auto root = world.scene.Find("actors")->Id();
    for (int i = 0; i < 32; ++i)
    {
        level.infiniteWorld.Update(world.player, world.scene, root);
    }
    std::string id;
    Vec3 head;
    for (const auto& entry : level.infiniteWorld.Chunks())
    {
        for (const auto& resource : entry.second.resources)
        {
            const Vec3 from = resource.harvest.position + Vec3{0, -resource.harvest.position.y, -3};
            if (id.empty() && resource.harvest.Item() == ResourceItem::Wood && level.CanWalk(from) &&
                level.infiniteWorld.CanHarvest(resource, from, resource.harvest.position, world.scene))
            {
                id = resource.id;
                head = resource.harvest.position;
                world.player = from;
            }
        }
    }
    assert(!id.empty());
    const auto expected = RollTreeHarvestRewards(level.seed, id);
    level.inventory = Inventory{};
    assert(level.inventory.Add(ResourceItem::Axe, 1) && level.inventory.Select(0, 0));
    assert(level.inventory.Add(ResourceItem::Pickaxe, 23));
    for (int i = 0; i < 256; ++i)
    {
        LootBag drop;
        drop.instance = 1000 + i;
        drop.harvestDrop = true;
        assert(drop.contents.Add(ResourceItem::Twig, 1));
        level.loot.push_back(drop);
    }
    assert(world.neckAction.StartTailGather(0, id, head, true));
    level.ResolveNeckHit(world, head, NeckAction::Gather);
    assert(level.loot.size() == 256 && level.inventory.At(0).durability == 64);
    level.loot.clear();
    for (int hit = 0; hit < 2; ++hit)
    {
        world.neckAction.Reset();
        assert(world.neckAction.StartTailGather(0, id, head, true));
        level.ResolveNeckHit(world, head, NeckAction::Gather);
    }
    assert(level.loot.size() == expected.DropCount());
    assert(level.loot[0].contents.Count(ResourceItem::Wood) == expected.wood);
    assert(level.inventory.Count(ResourceItem::Wood) == 0);
    assert(!world.scene.IsActive(world.scene.Find(id)->Id()));
    level.ResolveNeckHit(world, head, NeckAction::Gather);
    assert(level.loot.size() == expected.DropCount());
}

int main()
{
    TestStreamTreeDrop();
    bool combinations[4]{};
    bool woodCounts[2]{};
    int twigRolls = 0, resinRolls = 0;
    for (unsigned seed = 0; seed < 4096; ++seed)
    {
        const auto roll = RollTreeHarvestRewards(seed, "stream/resource/7");
        const auto repeat = RollTreeHarvestRewards(seed, "stream/resource/7");
        assert(roll.wood >= 2 && roll.wood <= 3);
        assert(roll.wood == repeat.wood && roll.twig == repeat.twig && roll.resin == repeat.resin);
        combinations[int(roll.twig) * 2 + int(roll.resin)] = true;
        woodCounts[roll.wood - 2] = true;
        twigRolls += roll.twig;
        resinRolls += roll.resin;
    }
    assert(woodCounts[0] && woodCounts[1]);
    for (bool seen : combinations)
    {
        assert(seen);
    }
    assert(twigRolls > 1600 && twigRolls < 2500 && resinRolls > 1250 && resinRolls < 1650);
    auto& clock = TimeWeatherManager::Instance();
    const auto daySettings = clock.Settings();
    assert(clock.Restore(daySettings, daySettings.secondsPerDay * 20.0 / 24.0));
    int nightTwig = 0, nightResin = 0;
    for (unsigned seed = 0; seed < 4096; ++seed)
    {
        const auto roll = RollTreeHarvestRewards(seed, "stream/resource/7");
        nightTwig += roll.twig;
        nightResin += roll.resin;
    }
    assert(nightTwig == twigRolls && nightResin > 2450 && nightResin < 2850);
    assert(clock.Configure(daySettings));
    Inventory packed;
    assert(packed.Add(ResourceItem::Axe, 1) && packed.Select(0, 0));
    assert(packed.Add(ResourceItem::Pickaxe, 23));
    StatComponent stats;
    HarvestableObject tree(ResourceItem::Wood, {0, 0, 0});
    assert(tree.ApplyHit(HitSource::Neck, 1, {}, 999, stats, packed, 3, true) == HarvestResult::Collected);
    assert(packed.Count(ResourceItem::Wood) == 0 && tree.RewardCount() == 3);
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    const auto expected = RollTreeHarvestRewards(level.seed, "resource/0");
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
            break;
        }
    }
    world.SynchronizeScene(false);
    assert(world.neckAction.StartTailGather(0, "resource/0", point, true));
    level.ResolveNeckHit(world, point, NeckAction::Gather);
    assert(level.loot.empty());
    world.neckAction.Reset();
    assert(world.neckAction.StartTailGather(0, "resource/0", point, true));
    level.ResolveNeckHit(world, point, NeckAction::Gather);
    assert(level.resources[0].Depleted() && level.loot.size() == expected.DropCount());
    assert(level.inventory.Count(ResourceItem::Wood) == 5);
    level.ResolveNeckHit(world, point, NeckAction::Gather);
    assert(level.loot.size() == expected.DropCount());
    world.neckAction.Reset();
    assert(level.loot[0].harvestDrop && !level.loot[0].deathDrop);
    assert(level.loot[0].contents.Count(ResourceItem::Wood) == expected.wood);
    int twig = 0, resin = 0;
    for (const auto& drop : level.loot)
    {
        twig += drop.contents.Count(ResourceItem::Twig);
        resin += drop.contents.Count(ResourceItem::Resin);
    }
    assert(twig == int(expected.twig) && resin == int(expected.resin));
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
    assert(copy.loot.size() == expected.DropCount());
    assert(copy.loot[0].contents.Count(ResourceItem::Wood) == expected.wood);
    Input idle;
    copy.Update(*restored, idle, 121);
    assert(copy.loot.size() == expected.DropCount());
    restored->player = {0, 0, 0};
    restored->SynchronizeScene(false);
    Input pickup;
    copy.inventory = Inventory{};
    assert(copy.inventory.Add(ResourceItem::Pickaxe, Inventory::Capacity));
    pickup.pressed['r'] = true;
    restored->Update(1.f / 60, pickup);
    assert(copy.loot.size() == expected.DropCount());
    assert(copy.loot[0].contents.Count(ResourceItem::Wood) == expected.wood);
    copy.inventory = Inventory{};
    copy.intro.stage = 3;
    copy.intro.survivalMode = false;
    copy.intro.speaking = false;
    copy.intro.wood = 0;
    pickup.pressed['r'] = true;
    restored->Update(1.f / 60, pickup);
    assert(copy.inventory.Count(ResourceItem::Wood) == expected.wood);
    assert(copy.inventory.Count(ResourceItem::Twig) == int(expected.twig));
    assert(copy.inventory.Count(ResourceItem::Resin) == int(expected.resin));
    assert(copy.intro.wood == expected.wood);
    assert(copy.loot.empty());
}
