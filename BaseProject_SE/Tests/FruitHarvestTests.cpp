#include "../SimpleGame/HarvestableObject.h"
#include <cassert>

using namespace tutorial;

int main()
{
    for (ResourceItem item : {ResourceItem::Seaweed, ResourceItem::Snail, ResourceItem::PlantFiber,
                              ResourceItem::Clay, ResourceItem::Mushroom})
    {
        HarvestableObject resource(item, {});
        StatComponent stats;
        Inventory inventory;
        assert(resource.ApplyHit(HitSource::Neck, 1, {}, 1, stats, inventory) == HarvestResult::Collected);
        assert(resource.Depleted() && inventory.Count(item) == (item == ResourceItem::Snail ? 1 : 2));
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
