#include "../SimpleGame/HarvestableObject.h"
#include <cassert>
#include <limits>

using namespace tutorial;

void TestRecipes()
{
    Inventory inventory;
    assert(!CraftingSystem::Craft(inventory, 0));
    assert(!CraftingSystem::Craft(inventory, 99));
    inventory.GiveStarterMaterials();
    assert(CraftingSystem::Craft(inventory, 0));
    assert(inventory.Count(ResourceItem::Wood) == 3 && inventory.Count(ResourceItem::Stone) == 2);
    assert(CraftingSystem::Craft(inventory, 1));
    assert(inventory.Count(ResourceItem::Wood) == 0 && inventory.Count(ResourceItem::Stone) == 0);
    assert(inventory.Count(ResourceItem::Pickaxe) == 1 && inventory.Count(ResourceItem::Axe) == 1);
    assert(!CraftingSystem::Craft(inventory, 0));
    assert(inventory.Count(ResourceItem::Pickaxe) == 1);

    Inventory full;
    full.GiveStarterMaterials();
    assert(full.Add(ResourceItem::Pickaxe, 9999));
    assert(!CraftingSystem::Craft(full, 0));
    assert(full.Count(ResourceItem::Wood) == 5 && full.Count(ResourceItem::Stone) == 5);
    assert(!full.Remove(ResourceItem::Wood, 6));
    assert(!full.Remove(ResourceItem::Wood, -1));
    assert(!full.Remove(ResourceItem::Count, 1));
    assert(Inventory::Slot(std::numeric_limits<int>::max(), 0) == ResourceItem::Count);
    assert(!full.Select(1, 7));

    for (size_t i = 2; i < CraftingSystem::Recipes().size(); ++i)
    {
        Inventory supplies;
        supplies.Add(ResourceItem::Wood, 10);
        supplies.Add(ResourceItem::Stone, 10);
        supplies.Add(ResourceItem::Seaweed, 10);
        const auto& recipe = CraftingSystem::Recipes()[i];
        assert(CraftingSystem::Craft(supplies, i));
        assert(supplies.Count(recipe.output) == 1);
        assert(supplies.Count(ResourceItem::Wood) == 10 - recipe.wood);
        assert(supplies.Count(ResourceItem::Stone) == 10 - recipe.stone);
        assert(supplies.Count(ResourceItem::Seaweed) == 10 - recipe.seaweed);
    }
}

void TestToolGateAndEquipment()
{
    Inventory inventory;
    StatComponent stats;
    Vec3 head{0, 1, 0};
    HarvestableObject rock(ResourceItem::Stone, head);
    assert(rock.ApplyHit(HitSource::Neck, 1, head, 99, stats, inventory) == HarvestResult::ToolRequired);
    assert(rock.Durability() == 28 && stats.totalExperience == 0);
    inventory.Add(ResourceItem::Pickaxe, 1);
    inventory.Add(ResourceItem::Axe, 1);
    assert(inventory.Select(0, 3));
    assert(rock.ApplyHit(HitSource::Neck, 1, head, 99, stats, inventory) == HarvestResult::ToolRequired);
    assert(inventory.Select(0, 2));
    assert(rock.ApplyHit(HitSource::Neck, 1, head, 99, stats, inventory) == HarvestResult::Collected);
    assert(inventory.Count(ResourceItem::Stone) == 2 && stats.totalExperience == 40);
    HarvestableObject tree(ResourceItem::Wood, head);
    assert(tree.ApplyHit(HitSource::Neck, 2, head, 99, stats, inventory) == HarvestResult::ToolRequired);
    inventory.Select(0, 3);
    assert(tree.ApplyHit(HitSource::Neck, 2, head, 99, stats, inventory) == HarvestResult::Collected);

    inventory.Add(ResourceItem::WinterCoat, 1);
    inventory.Select(0, 4);
    assert(inventory.ProtectsFromCold(-10) && !inventory.ProtectsFromCold(15));
    inventory.Select(0, 3);
    assert(inventory.Equipped(ResourceItem::Axe) && inventory.Equipped(ResourceItem::WinterCoat));
    inventory.Add(ResourceItem::Umbrella, 1);
    inventory.Select(0, 5);
    assert(!inventory.ProtectsFromCold(-10) && inventory.ProtectsFromRain());
    assert(inventory.ProtectsFromHeat(35, true) && !inventory.ProtectsFromHeat(35, false));
    inventory.Add(ResourceItem::IceBag, 1);
    inventory.Select(0, 6);
    assert(inventory.ProtectsFromHeat(35, false) && !inventory.ProtectsFromRain());
    inventory.Select(0, 6);
    assert(!inventory.ProtectsFromHeat(35, false));
}

int main()
{
    TestRecipes();
    TestToolGateAndEquipment();
}
