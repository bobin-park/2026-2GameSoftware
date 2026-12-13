#include "../SimpleGame/HarvestableObject.h"
#include "../SimpleGame/FirstLevel.h"
#include "../SimpleGame/SaveSystem.h"
#include <cassert>

using namespace tutorial;

void TestNocturnalHarvest(ResourceItem item)
{
    auto& clock = TimeWeatherManager::Instance();
    TimeWeatherSettings settings{};
    assert(clock.Configure(settings));
    World world;
    world.StartFirstLevel(42);
    auto& level = *world.firstLevel;
    level.resources.emplace_back(item, Vec3{18.f, -.25f, 18.f});
    auto& snail = level.resources.back();
    assert(!snail.AvailableToHarvest());
    assert(snail.ApplyHit(HitSource::Neck, 1, snail.position, 1, level.stats, level.inventory) ==
           HarvestResult::Miss);

    const double night = settings.secondsPerDay * 20.0 / 24.0;
    assert(clock.Restore(settings, night));
    assert(snail.AvailableToHarvest());
    assert(snail.ApplyHit(HitSource::Neck, 2, snail.position, 1, level.stats, level.inventory) ==
           HarvestResult::Collected);
    assert(level.inventory.Count(item) == 1 && !snail.RefreshNocturnal());

    std::string bytes, error;
    assert(SaveSystem::Encode(world, bytes, error));
    TimeWeatherSettings restoredSettings;
    double seconds = 0;
    auto loaded = SaveSystem::Decode(bytes, restoredSettings, seconds, error);
    assert(loaded && seconds == night);
    auto& restored = loaded->firstLevel->resources.back();
    assert(restored.Item() == item && !restored.RefreshNocturnal());
    assert(clock.Restore(settings, settings.secondsPerDay * 25.0 / 24.0));
    assert(!restored.RefreshNocturnal() && !restored.AvailableToHarvest());
    assert(clock.Restore(settings, settings.secondsPerDay * 32.0 / 24.0));
    assert(!restored.RefreshNocturnal() && !restored.AvailableToHarvest());
    assert(clock.Restore(settings, night + settings.secondsPerDay));
    assert(restored.RefreshNocturnal() && restored.AvailableToHarvest());
    assert(clock.Configure(settings));
}

void TestFrozenLakeHarvest()
{
    TimeWeatherSettings settings{};
    auto& clock = TimeWeatherManager::Instance();
    const double winterNight = (3.0 * settings.daysPerSeason + 20.0 / 24.0) * settings.secondsPerDay;
    HarvestableObject seaweed(ResourceItem::Seaweed, {});
    HarvestableObject snail(ResourceItem::Snail, {});
    assert(clock.Restore(settings, winterNight));
    assert(clock.State().LakeFrozen());
    assert(!seaweed.AvailableToHarvest() && !snail.AvailableToHarvest());

    const double springNight = 20.0 / 24.0 * settings.secondsPerDay;
    assert(clock.Restore(settings, springNight));
    assert(!clock.State().LakeFrozen());
    assert(seaweed.AvailableToHarvest() && snail.AvailableToHarvest());
    assert(clock.Configure(settings));
}

int main()
{
    TestFrozenLakeHarvest();
    TestNocturnalHarvest(ResourceItem::Snail);
    TestNocturnalHarvest(ResourceItem::NightFlower);
    for (ResourceItem item : {ResourceItem::Seaweed, ResourceItem::PlantFiber,
                              ResourceItem::Clay, ResourceItem::Mushroom})
    {
        HarvestableObject resource(item, {});
        StatComponent stats;
        Inventory inventory;
        assert(resource.ApplyHit(HitSource::Neck, 1, {}, 1, stats, inventory) == HarvestResult::Collected);
        assert(resource.Depleted() && inventory.Count(item) == 2);
        assert(resource.ApplyHit(HitSource::Neck, 2, {}, 1, stats, inventory) == HarvestResult::Miss);
    }
    for (ResourceItem item : {ResourceItem::Banana, ResourceItem::Coconut})
    {
        HarvestableObject tree(item, {0, 3, 0});
        tree.SetFruitCount(2);
        StatComponent stats;
        Inventory inventory;
        assert(tree.FruitCount() == 2 && tree.FruitAvailable(0) && tree.FruitAvailable(1));
        assert(tree.ApplyHit(HitSource::Body, 1, tree.FruitPosition(0), 1, stats, inventory) ==
               HarvestResult::Miss);
        assert(tree.ApplyHit(HitSource::Neck, 2, tree.FruitPosition(0), 1, stats, inventory) ==
               HarvestResult::Collected);
        assert(inventory.Count(item) == 1 && !tree.FruitAvailable(0) && tree.FruitAvailable(1));
        assert(!tree.Depleted() && tree.KeepsTree());
        assert(tree.ApplyHit(HitSource::Neck, 2, tree.FruitPosition(1), 999, stats, inventory) ==
               HarvestResult::Miss);
        assert(tree.ApplyHit(HitSource::Neck, 3, tree.FruitPosition(0), 999, stats, inventory) ==
               HarvestResult::Miss);
        HarvestableObject saved = tree;
        assert(!saved.FruitAvailable(0) && saved.FruitAvailable(1));
        assert(saved.ApplyHit(HitSource::Neck, 4, saved.FruitPosition(1), 1, stats, inventory) ==
               HarvestResult::Collected);
        assert(saved.Depleted() && saved.KeepsTree() && inventory.Count(item) == 2);
        assert(saved.ApplyHit(HitSource::Neck, 5, saved.FruitPosition(1), 999, stats, inventory) ==
               HarvestResult::Miss);
        HarvestableObject single(item, {});
        single.SetFruitCount(1);
        assert(single.ApplyHit(HitSource::Neck, 6, {}, 1, stats, inventory) == HarvestResult::Collected);
        assert(single.Depleted() && inventory.Count(item) == 3);
        Inventory full;
        assert(full.Add(ResourceItem::Axe, Inventory::Capacity));
        HarvestableObject blocked(item, {});
        blocked.SetFruitCount(2);
        const int experience = stats.totalExperience;
        assert(blocked.ApplyHit(HitSource::Neck, 7, blocked.FruitPosition(0), 1, stats, full) ==
               HarvestResult::InventoryFull);
        assert(blocked.FruitAvailable(0) && blocked.FruitAvailable(1));
        assert(stats.totalExperience == experience);
    }
}
